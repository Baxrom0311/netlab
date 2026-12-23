/* PROVENANCE: the reference's own process model utilities/oms/oms_failrec.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m oms_failrec -mod_dirs C:\Users\Docker\nlgen_pr
 * (7608 bytes, 269 lines as generated; sha256 9232b6000d9fe9d57a50ca78d3ab1c067ccc4228e22c7f5e6f2d6ae0438e5b26).
 * The installation ships this model as a .pr.m only. Manifest row: model `oms_failrec` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum. Not our
 * work. Used under the permission recorded in sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: oms_failrec.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char oms_failrec_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA53 6B2AFA53 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include	"oms_failrec_support.h"
#include	"oms_tan.h"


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
	} oms_failrec_state;


/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	oms_failrec_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((oms_failrec_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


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
	void oms_failrec (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_oms_failrec_init (int * init_block_ptr);
	void _op_oms_failrec_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_oms_failrec_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_oms_failrec_alloc (VosT_Obtype, int);
	void _op_oms_failrec_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
oms_failrec (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (oms_failrec ());

		{
		/* Temporary Variables */
		Objid		my_objid;
		Boolean		failrec_modeling;
		Objid		node_objid;
		Objid		subnet_objid;
		Objid		node_failrec_comp_attr_objid;
		Objid		link_failrec_comp_attr_objid;
		char		link_failrec_file_str[128];
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("oms_failrec")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "oms_failrec [init enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_failrec [init enter execs]", state0_enter_exec)
				{
				/* Obtain the object identifier of the supporunding module	*/
				my_objid = op_id_self ();
				
				/* Check to see if this node is being used to model failure	*/
				/* recovery.												*/
				op_ima_obj_attr_get (my_objid, "Failure/Recovery Modeling", &failrec_modeling);
				
				/* Perform further actions only if this node is being used	*/
				/* to model failure and recovery cases.						*/
				if (failrec_modeling == OPC_TRUE)
					{
					/* Obtain the object identifier of the surrounding node.	*/
					node_objid = op_topo_parent (my_objid);
				
					/* Obtain the object identifier of the parent subnet.		*/
					subnet_objid = op_topo_parent (node_objid);
				
					/* Obtain the object identifier of the node failure and		*/
					/* reovery configuration specification compound attribute.	*/
					op_ima_obj_attr_get (my_objid, "Node Failure/Recovery Configuration", &node_failrec_comp_attr_objid);
				
					/* Obtain the object identifier of the link failure and		*/
					/* reovery configuration specification compound attribute.	*/
					op_ima_obj_attr_get (my_objid, "Link Failure/Recovery Configuration", &link_failrec_comp_attr_objid);
				
					/* Initialize the failure recovery handler package with the	*/
					/* information available at this node.						*/
					oms_failrec_info_record_init (OmsC_Failrec_Objtype_Node, subnet_objid, node_failrec_comp_attr_objid);
					oms_failrec_info_record_init (OmsC_Failrec_Objtype_Link, subnet_objid, link_failrec_comp_attr_objid);
					
					/* Obtain the object identifier of the link failure and		*/
					/* reovery configuration file specification file name.	*/
					op_ima_obj_attr_get (my_objid, "Link Failure/Recovery Configuration File", link_failrec_file_str);
				
					/* If the attribute is set to a filename import the file for use. */
					if (strcmp (link_failrec_file_str, "NOT_USED"))
						{
						/* Create a new compound object to pass to 				*/
						/* oms_failrec_info_record_init () using the given file */
						/* name.												*/
						oms_failrec_info_record_init_from_file (OmsC_Failrec_Objtype_Link, 
																subnet_objid, 
																link_failrec_file_str);
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"oms_failrec")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "oms_failrec [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_MISSING ("init")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"oms_failrec")
		}
	}




void
_op_oms_failrec_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_oms_failrec_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_oms_failrec_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_oms_failrec_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_oms_failrec_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (oms_failrec)",
		sizeof (oms_failrec_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_oms_failrec_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	oms_failrec_state * ptr;
	FIN_MT (_op_oms_failrec_alloc (obtype))

	ptr = (oms_failrec_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "oms_failrec [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_oms_failrec_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{

	FIN_MT (_op_oms_failrec_svar (gen_ptr, var_name, var_p_ptr))

	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

