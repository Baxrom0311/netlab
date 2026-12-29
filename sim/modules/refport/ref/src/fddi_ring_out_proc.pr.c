/* PROVENANCE: the reference's own process model fddi/fddi_ring_out_proc.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m fddi_ring_out_proc -mod_dirs C:\Users\Docker\nlgen_pr
 * (10535 bytes, 372 lines as generated; sha256 10e23e378d306a782dc7be0a22b4bb31fbda2ff1ec183217e38be83a80d380e2).
 * The installation ships this model as a .pr.m only. Manifest row: model `fddi_ring_out_proc` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: fddi_ring_out_proc.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char fddi_ring_out_proc_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA32 6B2AFA32 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include 	"oms_tan.h"
#include	"fddi.h"

#define BEG_SIM (op_intrpt_type() == OPC_INTRPT_BEGSIM)
#define PK_ARRIVAL (op_intrpt_type() == OPC_INTRPT_STRM) 

#define IN_STRM_0 	0
#define IN_STRM_1   1
#define IN_STRM_2	2

#define OUT_STRM_0  0
#define OUT_STRM_1  1
#define OUT_STRM_2	2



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
	Objid	                  		my_id                                           ;
	Objid	                  		strm_id                                         ;
	Objid	                  		tx_id                                           ;
	int	                    		module_connected                                ;
	Objid	                  		dest_mac_objid                                  ;
	int	                    		dest_strm_index                                 ;
	} fddi_ring_out_proc_state;

#define my_id                   		op_sv_ptr->my_id
#define strm_id                 		op_sv_ptr->strm_id
#define tx_id                   		op_sv_ptr->tx_id
#define module_connected        		op_sv_ptr->module_connected
#define dest_mac_objid          		op_sv_ptr->dest_mac_objid
#define dest_strm_index         		op_sv_ptr->dest_strm_index

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	fddi_ring_out_proc_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((fddi_ring_out_proc_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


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
	void fddi_ring_out_proc (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_fddi_ring_out_proc_init (int * init_block_ptr);
	void _op_fddi_ring_out_proc_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_fddi_ring_out_proc_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_fddi_ring_out_proc_alloc (VosT_Obtype, int);
	void _op_fddi_ring_out_proc_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
fddi_ring_out_proc (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (fddi_ring_out_proc ());

		{
		/* Temporary Variables */
		Packet*	pkptr;
		int		pk_strm;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("fddi_ring_out_proc")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "fddi_ring_out_proc [init enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_ring_out_proc [init enter execs]", state0_enter_exec)
				{
				/* Determine whether or not a module is attached to the transmitter */
				my_id = op_id_self();
				tx_id = op_topo_assoc(my_id,OPC_TOPO_ASSOC_OUT,OPC_OBJTYPE_PTTX,0);
				if ((op_topo_assoc_count(tx_id,OPC_TOPO_ASSOC_OUT,OPC_OBJTYPE_LKDUP) == 0) &&
				    (op_topo_assoc_count(tx_id,OPC_TOPO_ASSOC_OUT,OPC_OBJTYPE_LKSIMP) == 0))
						{
						module_connected = OPC_FALSE;
						}
				else
					{
					module_connected = OPC_TRUE;
				 
					/* Determine if the model is to make use of the 		*/
					/* simulation acceleration mechanism.  If yes, packet	*/ 
					/* will be delivered to the destination mac directly    */
					/* without going through the pipeline stages.			*/
					fddi_tx_accelerate_attr_read ();
				
					if (fddi_tx_accelerate ())
						{
						oms_tan_destination_info_obtain (
									my_id, 
									OMSC_TAN_STRM_INVALID,
									&dest_mac_objid,
									&dest_strm_index);
				    	}
				    }
				
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "fddi_ring_out_proc [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "wait", "tr_0", "fddi_ring_out_proc [init -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "wait", state1_enter_exec, "fddi_ring_out_proc [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"fddi_ring_out_proc")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "fddi_ring_out_proc [wait exit execs]")


			/** state (wait) transition processing **/
			FSM_TRANSIT_ONLY ((PK_ARRIVAL), 2, state2_enter_exec, ;, wait, "PK_ARRIVAL", "", "wait", "arrv", "tr_2", "fddi_ring_out_proc [wait -> arrv : PK_ARRIVAL / ]")
				/*---------------------------------------------------------*/



			/** state (arrv) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "arrv", state2_enter_exec, "fddi_ring_out_proc [arrv enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_ring_out_proc [arrv enter execs]", state2_enter_exec)
				{
				/* If a module is connected to the transmitter, send the packet */
				/* to that transmitter. If there is no module connected to the  */
				/* transmitter, send the packet to the next consecutive processor. */
				pk_strm = op_intrpt_strm();
				pkptr = op_pk_get(pk_strm);
				if (module_connected == OPC_TRUE)
					{
						if (fddi_tx_accelerate ())
							{
							op_pk_deliver (pkptr, dest_mac_objid, dest_strm_index);
							}
						else
							{
							op_pk_send(pkptr,OUT_STRM_2);
							}
					 
					}
				else
					{
					op_pk_send(pkptr,OUT_STRM_1);
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (arrv) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "arrv", "fddi_ring_out_proc [arrv exit execs]")


			/** state (arrv) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "arrv", "wait", "tr_3", "fddi_ring_out_proc [arrv -> wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"fddi_ring_out_proc")
		}
	}




void
_op_fddi_ring_out_proc_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_fddi_ring_out_proc_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_fddi_ring_out_proc_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_fddi_ring_out_proc_svar function. */
#undef my_id
#undef strm_id
#undef tx_id
#undef module_connected
#undef dest_mac_objid
#undef dest_strm_index

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_fddi_ring_out_proc_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_fddi_ring_out_proc_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (fddi_ring_out_proc)",
		sizeof (fddi_ring_out_proc_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_fddi_ring_out_proc_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	fddi_ring_out_proc_state * ptr;
	FIN_MT (_op_fddi_ring_out_proc_alloc (obtype))

	ptr = (fddi_ring_out_proc_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "fddi_ring_out_proc [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_fddi_ring_out_proc_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	fddi_ring_out_proc_state		*prs_ptr;

	FIN_MT (_op_fddi_ring_out_proc_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (fddi_ring_out_proc_state *)gen_ptr;

	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("strm_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->strm_id);
		FOUT
		}
	if (strcmp ("tx_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tx_id);
		FOUT
		}
	if (strcmp ("module_connected" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->module_connected);
		FOUT
		}
	if (strcmp ("dest_mac_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_mac_objid);
		FOUT
		}
	if (strcmp ("dest_strm_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_strm_index);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

