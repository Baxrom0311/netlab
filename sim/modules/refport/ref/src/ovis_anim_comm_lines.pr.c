/* PROVENANCE: the reference's own process model 3dnv_examples/ovis_anim_comm_lines.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m ovis_anim_comm_lines -mod_dirs C:\Users\Docker\nlgen_pr
 * (15860 bytes, 555 lines as generated; sha256 0d3031fa1c72e04f789d4e23ea38b1966f83cd78073509b8e903df29dae617e9).
 * The installation ships this model as a .pr.m only. Manifest row: model `ovis_anim_comm_lines` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: ovis_anim_comm_lines.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ovis_anim_comm_lines_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A3F 6B2B1A3F 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include "ovis_transmission_anim.h"
#include "ovis_decoration.h"
#include "ovis_entity.h"
#include "ovis_layer.h"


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
	} ovis_anim_comm_lines_state;


/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ovis_anim_comm_lines_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ovis_anim_comm_lines_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static PrgT_Color		AnimI_Tx_Line_Color;
static unsigned char	AnimI_Tx_Line_Transparency;
static PrgT_Color		AnimI_Failed_Tx_Line_Color;
static unsigned char	AnimI_Failed_Tx_Line_Transparency;
static unsigned char	AnimI_Tx_Line_Thickness;
static unsigned char	AnimI_Failed_Tx_Line_Thickness;
static double			AnimI_Failed_Tx_Display_Duration;

static OvisT_Layer	* AnimI_Line_Layer;

typedef struct
	{
	Evhandle		undisplay_evh;
	OvisT_3D_Line	* line_ptr;
	int				undisplay_scheduled;
	int				active_tx_count;
	
	} AnimT_Line_State;

static void
anim_line_undisplay (void * vstate_ptr, int code)
	{
	AnimT_Line_State	* state_ptr = (AnimT_Line_State *) vstate_ptr;
	
	/* self-scheduled interrupt to undisplay line for failed transmission */
	FIN (anim_line_undisplay);
	
	Ovis_Decoration_Destroy (state_ptr->line_ptr);
	prg_mem_free (state_ptr);
	
	FOUT;
	}

static AnimT_Line_State *
anim_line_setup (OvisT_Reception * rcpt_ptr, int ended, int failed)
	{
	OvisT_Entity 		* tx_ent_ptr;
	OvisT_Entity 		* rx_ent_ptr;
	unsigned int		count, i;
	OvisT_3D_Position	o1, o2;
	
	AnimT_Line_State	* state_ptr;
	
	static Pmohandle	pmo = 0;
	
	// display or undisplay line for ongoing or failed transmission
	FIN (anim_line_setup);
	
	tx_ent_ptr = Ovis_Transmitter_Entity_Get (Ovis_Transmission_Transmitter_Get (
		Ovis_Reception_Transmission_Get (rcpt_ptr)));
	rx_ent_ptr = Ovis_Receiver_Entity_Get (Ovis_Reception_Receiver_Get (rcpt_ptr));
	
	if (tx_ent_ptr == rx_ent_ptr)
		FRET (VOSC_NIL);
	
	// find existing transmission line
	count = Ovis_Entity_Attached_Decoration_Count (tx_ent_ptr);
	for (i=0; i < count; i++)
		{
		OvisT_Decoration * dec_ptr = Ovis_Entity_Attached_Decoration_Nth (tx_ent_ptr, i);
		
		if (Ovis_Decoration_Type_Get (dec_ptr) != OvisC_Decoration_3D_Line ||
			Ovis_Decoration_Parent_Layer_Count (dec_ptr) != 1 ||
			Ovis_Decoration_Parent_Layer_Nth (dec_ptr, 0) != AnimI_Line_Layer)
			continue;
		
		/* make sure line connects tx to rx */
		Ovis_3D_Line_Endpoints_Get (dec_ptr, &o1, &o2);
		if (o1.type != OvisC_Position_Attach_Entity ||
			o1.data.entity_ptr != tx_ent_ptr ||
			o2.type != OvisC_Position_Attach_Entity ||
			o2.data.entity_ptr != rx_ent_ptr)
			continue;
		
		/* Found existing line. Cancel pending un-display event (if any) */
		state_ptr = (AnimT_Line_State *) Ovis_Decoration_State_Get (dec_ptr);
		if (state_ptr->undisplay_scheduled)
			{
			op_ev_cancel (state_ptr->undisplay_evh);
			state_ptr->undisplay_scheduled = 0;
			}
		
		if (failed)
			{
			// implies ended. see if failed tx animation enabled 
			if (AnimI_Failed_Tx_Line_Thickness)
				{				
				Ovis_Decoration_Color_Set (dec_ptr, AnimI_Failed_Tx_Line_Color);
				Ovis_Decoration_Transparency_Set (dec_ptr, AnimI_Failed_Tx_Line_Transparency);
				Ovis_Line_Thickness_Set (dec_ptr, AnimI_Failed_Tx_Line_Thickness);
			
				/* schedule interrupt to remove this line in a little while */
				state_ptr->undisplay_evh = op_intrpt_schedule_call (
					op_sim_time () + AnimI_Failed_Tx_Display_Duration, 0, anim_line_undisplay, state_ptr);
			
				state_ptr->undisplay_scheduled = 1;
				}
			else
				{
				// destroy line if there are no more active transmissions
				if (--(state_ptr->active_tx_count) == 0)
					{
					Ovis_Decoration_Destroy (dec_ptr);
					prg_mem_free (state_ptr);
					state_ptr = OPC_NIL;
					}
				}
			}
		else
			{
			if (ended)
				{
				// destroy line if there are no more active transmissions
				if (--(state_ptr->active_tx_count) == 0)
					{
					Ovis_Decoration_Destroy (dec_ptr);
					prg_mem_free (state_ptr);
					state_ptr = OPC_NIL;
					}
				}
			else
				{
				// started
				Ovis_Decoration_Color_Set (dec_ptr, AnimI_Tx_Line_Color);
				Ovis_Decoration_Transparency_Set (dec_ptr, AnimI_Tx_Line_Transparency);
				Ovis_Line_Thickness_Set (dec_ptr, AnimI_Tx_Line_Thickness);
				state_ptr->active_tx_count ++;
				}
			}
		
		FRET (state_ptr);
		}
	
	// check if new line has to be created 
	if ((failed && !AnimI_Failed_Tx_Line_Thickness) ||
		(ended && !failed) ||
		(!ended && !AnimI_Tx_Line_Thickness))
		FRET (VOSC_NIL)
	
	// create new line
	if (!pmo)
		{
		pmo = prg_pmo_define ("Transmission Animation Line State", sizeof (AnimT_Line_State), 10);
		}
	
	state_ptr = (AnimT_Line_State *) prg_pmo_alloc (pmo);
	
	Ovis_3D_Position_Entity_Set (&o1, tx_ent_ptr);
	Ovis_3D_Position_Entity_Set (&o2, rx_ent_ptr);
	
	if (failed)
		{
		state_ptr->line_ptr = Ovis_Decoration_3D_Line_Create (o1, o2, AnimI_Failed_Tx_Line_Color,
			AnimI_Failed_Tx_Line_Thickness, AnimI_Line_Layer, OPC_NIL, state_ptr);
		Ovis_Decoration_Transparency_Set (state_ptr->line_ptr, AnimI_Failed_Tx_Line_Transparency);
		
		/* schedule interrupt to remove this line in a little while */
		state_ptr->undisplay_evh = op_intrpt_schedule_call (
			op_sim_time () + AnimI_Failed_Tx_Display_Duration, 0, anim_line_undisplay, state_ptr);
		
		state_ptr->undisplay_scheduled = 1;
		}
	else
		{
		state_ptr->line_ptr = Ovis_Decoration_3D_Line_Create (o1, o2, AnimI_Tx_Line_Color,
			AnimI_Tx_Line_Thickness, AnimI_Line_Layer, OPC_NIL, state_ptr);
		Ovis_Decoration_Transparency_Set (state_ptr->line_ptr, AnimI_Tx_Line_Transparency);
		
		state_ptr->active_tx_count ++;
		}
	/* And make the line shown above terrain instead of through it	*/
	Ovis_3D_Line_Draw_Mode_Set (state_ptr->line_ptr,
		OvisC_3D_Line_Draw_Mode_Projected);
	
	FRET (state_ptr);
	}

static void *
anim_rcpt_init (OvisT_Reception * rcpt_ptr)
	{
	AnimT_Line_State * state_ptr = OPC_NIL;
	
	FIN (anim_rcpt_init);
	
	// if necessary, create line representing the transmission 
	if (AnimI_Tx_Line_Thickness)
		{
		state_ptr = anim_line_setup (rcpt_ptr, 0, 0);
		}
	
	FRET (VOSC_NIL);
	}

static void 
anim_rcpt_destroy (OvisT_Reception * rcpt_ptr, OvisT_Xmit_Stage stage, void * state_ptr)
	{
	FIN (anim_rcpt_destroy);
	
	// destroy line for transssion or create different line for failed transmission
	anim_line_setup (rcpt_ptr, 1, 
		stage != OvisC_Xmit_Stage_End_Success);
	
	FOUT;
	}



static OvisT_Wireless_Animation_Callbacks	AnimI_Wireless_Callbacks = 
	{
		{
		OPC_NIL, /* tx init */
		OPC_NIL, /* tx destroy */
		OPC_NIL, /* rx init */
		OPC_NIL, /* rx destroy */
		OPC_NIL, /* xmit init */
		OPC_NIL, /* xmit destroy */
		anim_rcpt_init, /* rcpt init */
		anim_rcpt_destroy, /* rcpt destroy */
		OPC_NIL, /* xmit start */
		OPC_NIL, /* xmit end */
		OPC_NIL, /* rcpt start */
		OPC_NIL, /* rcpt end */
		},
		{
		OPC_NIL, /* rxgroup preset */
		OPC_NIL, /* rxgroup postset */
		OPC_NIL, /* rxgroup increase */
		OPC_NIL, /* rxgroup decrease */
		OPC_NIL /* broadcast */
		}
	};

static OvisT_Bus_Animation_Callbacks	AnimI_Bus_Callbacks = 
	{
		{
		OPC_NIL, /* tx init */
		OPC_NIL, /* tx destroy */
		OPC_NIL, /* rx init */
		OPC_NIL, /* rx destroy */
		OPC_NIL, /* xmit init */
		OPC_NIL, /* xmit destroy */
		anim_rcpt_init, /* rcpt init */
		anim_rcpt_destroy, /* rcpt destroy */
		OPC_NIL, /* xmit start */
		OPC_NIL, /* xmit end */
		OPC_NIL, /* rcpt start */
		OPC_NIL  /* rcpt end */
		},
		{
		OPC_NIL /* broadcast */
		}
	};

static OvisT_Ptpt_Link_Animation_Callbacks	AnimI_Ptpt_Link_Callbacks = 
	{
		{
		OPC_NIL, /* tx init */
		OPC_NIL, /* tx destroy */
		OPC_NIL, /* rx init */
		OPC_NIL, /* rx destroy */
		OPC_NIL, /* xmit init */
		OPC_NIL, /* xmit destroy */
		anim_rcpt_init, /* rcpt init */
		anim_rcpt_destroy, /* rcpt destroy */
		OPC_NIL, /* xmit start */
		OPC_NIL, /* xmit end */
		OPC_NIL, /* rcpt start */
		OPC_NIL /* rcpt end */
		}
	};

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
	void ovis_anim_comm_lines (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ovis_anim_comm_lines_init (int * init_block_ptr);
	void _op_ovis_anim_comm_lines_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ovis_anim_comm_lines_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ovis_anim_comm_lines_alloc (VosT_Obtype, int);
	void _op_ovis_anim_comm_lines_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ovis_anim_comm_lines (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ovis_anim_comm_lines ());

		{


		FSM_ENTER_NO_VARS ("ovis_anim_comm_lines")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "ovis_anim_comm_lines [init enter execs]")
				FSM_PROFILE_SECTION_IN ("ovis_anim_comm_lines [init enter execs]", state0_enter_exec)
				{
				if (Ovis_Network_Visualization_Is_Enabled (OPC_NIL) == OvisC_True)
					{
					int		i, count, track, trans;
					Objid	selfid = op_id_self ();
				
					// read attribute values
					op_ima_obj_attr_get_color (selfid, "Transmission Line Color", &AnimI_Tx_Line_Color);
					op_ima_obj_attr_get_int32 (selfid, "Transmission Line Transparency", &trans);
					AnimI_Tx_Line_Transparency = trans;
					op_ima_obj_attr_get_color (selfid, "Failed Transmission Line Color", &AnimI_Failed_Tx_Line_Color);
					op_ima_obj_attr_get_int32 (selfid, "Failed Transmission Line Transparency", &trans);
					AnimI_Failed_Tx_Line_Transparency = trans;
				
					op_ima_obj_attr_get_int32 (selfid, "Transmission Line Thickness", &i);
					AnimI_Tx_Line_Thickness = i & 0xFF;
				
					op_ima_obj_attr_get_int32 (selfid, "Failed Transmission Line Thickness", &i);
					AnimI_Failed_Tx_Line_Thickness = i & 0xFF;
				
					op_ima_obj_attr_get_dbl (selfid, "Failed Transmission Display Duration",
						&AnimI_Failed_Tx_Display_Duration);
				
					// enabled animation if either transmission or failed transmission line is to be displayed
					if (AnimI_Tx_Line_Thickness || AnimI_Failed_Tx_Line_Thickness)
						{
						// create layer for transmission lines
						AnimI_Line_Layer = Ovis_Layer_Create ("Transmission Lines", OPC_NIL,
							Ovis_Root_Layer_Get (), OvisC_True, OPC_NIL, OPC_NIL);
						
						op_ima_obj_attr_get_toggle (selfid, "Include Wireless Communications", &track);
						if (track)
							{
							count = op_topo_object_count (OPC_OBJTYPE_RATXCH);
							for (i=0; i < count; i++)
								{
								Objid	txch_objid = op_topo_object (OPC_OBJTYPE_RATXCH, i);
							
								Ovis_Wireless_Transmitter_Animation_Enable (txch_objid, &AnimI_Wireless_Callbacks);
								}
							}
				
						op_ima_obj_attr_get_toggle (selfid, "Include Bus Communications", &track);
						if (track)
							{
							count = op_topo_object_count (OPC_OBJTYPE_BUTXCH);
							for (i=0; i < count; i++)
								{
								Objid	txch_objid = op_topo_object (OPC_OBJTYPE_BUTXCH, i);
							
								Ovis_Bus_Transmitter_Animation_Enable (txch_objid, &AnimI_Bus_Callbacks);
								}
							}
				
						op_ima_obj_attr_get_toggle (selfid, "Include Point-to-point Communications", &track);
						if (track)
							{
							count = op_topo_object_count (OPC_OBJTYPE_PTTXCH);
							for (i=0; i < count; i++)
								{
								Objid	txch_objid = op_topo_object (OPC_OBJTYPE_PTTXCH, i);
							
								Ovis_Ptpt_Link_Transmitter_Animation_Enable (txch_objid, &AnimI_Ptpt_Link_Callbacks);
								}
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ovis_anim_comm_lines")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "ovis_anim_comm_lines [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_MISSING ("init")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ovis_anim_comm_lines")
		}
	}




void
_op_ovis_anim_comm_lines_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_ovis_anim_comm_lines_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ovis_anim_comm_lines_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ovis_anim_comm_lines_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ovis_anim_comm_lines_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ovis_anim_comm_lines)",
		sizeof (ovis_anim_comm_lines_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ovis_anim_comm_lines_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ovis_anim_comm_lines_state * ptr;
	FIN_MT (_op_ovis_anim_comm_lines_alloc (obtype))

	ptr = (ovis_anim_comm_lines_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ovis_anim_comm_lines [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ovis_anim_comm_lines_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{

	FIN_MT (_op_ovis_anim_comm_lines_svar (gen_ptr, var_name, var_p_ptr))

	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

