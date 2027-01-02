/* PROVENANCE: the reference's own process model 3dnv_examples/ovis_anim_rxgroup.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m ovis_anim_rxgroup -mod_dirs C:\Users\Docker\nlgen_pr
 * (12046 bytes, 421 lines as generated; sha256 1b2f99227bfe8933315ed7cd6f632602716d20d9984bf1d7dbed1ba1567380d7).
 * The installation ships this model as a .pr.m only. Manifest row: model `ovis_anim_rxgroup` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: ovis_anim_rxgroup.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ovis_anim_rxgroup_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A47 6B2B1A47 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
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
	} ovis_anim_rxgroup_state;


/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ovis_anim_rxgroup_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ovis_anim_rxgroup_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

/* Preferences */
static PrgT_Color		AnimI_Line_Color;
static unsigned char	AnimI_Line_Transparency;
static int				AnimI_Line_Thickness;
static int				AnimI_Show_Rx_Labels;

static OvisT_Layer	*	AnimI_Rxgroup_Line_Layer = OPC_NIL;
static OvisT_Layer	*	AnimI_Rxgroup_Label_Layer = OPC_NIL;

static void
anim_rxgroup_increase (OvisT_Transmitter * tx_ptr, OvisT_Receiver * rx_ptr)
	{
	OvisT_Entity		* ent1_ptr;
	OvisT_Entity		* ent2_ptr;
	OvisT_3D_Position	o1;
	OvisT_3D_Position	o2;
	OvisT_Decoration	* dec_ptr;
	int					dec_count, dec_index;
	
	FIN (anim_rxgroup_increase);

	ent1_ptr = Ovis_Transmitter_Entity_Get (tx_ptr);
	ent2_ptr = Ovis_Receiver_Entity_Get (rx_ptr);
	
	/* Find and reuse existing line if any. State of that line is a line reference count */
	dec_count = Ovis_Entity_Attached_Decoration_Count (ent1_ptr);

	for (dec_index = 0; dec_index < dec_count; dec_index++)
		{
		OvisT_Decoration * dec_ptr = Ovis_Entity_Attached_Decoration_Nth (ent1_ptr, dec_index);

		if (Ovis_Decoration_Type_Get (dec_ptr) != OvisC_Decoration_3D_Line)
			continue;

		/* see if this info is from out layer */
		if (Ovis_Decoration_Parent_Layer_Count (dec_ptr) != 1 ||
			Ovis_Decoration_Parent_Layer_Nth (dec_ptr, 0) != AnimI_Rxgroup_Line_Layer)
			continue;
	
	
		/* make sure line connects tx to rx */
		Ovis_3D_Line_Endpoints_Get (dec_ptr, &o1, &o2);
		if (o1.type != OvisC_Position_Attach_Entity ||
			o1.data.entity_ptr != ent1_ptr ||
			o2.type != OvisC_Position_Attach_Entity ||
			o2.data.entity_ptr != ent2_ptr)
			continue;
		
		/* Found existing line. Increment ref count */
		dec_index = (int) Ovis_Decoration_State_Get (dec_ptr);
		Ovis_Decoration_State_Set (dec_ptr, (void*) (dec_index+1));
		
		FOUT;
		}
	
	o1.type = OvisC_Position_Attach_Entity;
	o1.data.entity_ptr = ent1_ptr;
	o2.type = OvisC_Position_Attach_Entity;
	o2.data.entity_ptr = ent2_ptr;

	/* Add line connecting transmitter to receiver */
	dec_ptr = Ovis_Decoration_3D_Line_Create (o1, o2, AnimI_Line_Color, 
		AnimI_Line_Thickness, AnimI_Rxgroup_Line_Layer, VOSC_NIL, VOSC_NIL);
	Ovis_Decoration_Transparency_Set (dec_ptr, AnimI_Line_Transparency);
	/* And make the line shown above terrain instead of through it	*/
	Ovis_3D_Line_Draw_Mode_Set (dec_ptr, OvisC_3D_Line_Draw_Mode_Projected);

	/* Add label */
	if (AnimI_Show_Rx_Labels)
		{
		char	name [4096];
		size_t	sz = sizeof (name);
		OvisT_3D_Text * text_ptr;
		
		/* Create label near the transmitter node with the name of receiver node */
		Ovis_Entity_Hname_Get (ent2_ptr, &sz, name);
		
		/* label is attached to the line */
		Ovis_3D_Position_Decoration_Set (&o1, dec_ptr, 10);
		text_ptr = Ovis_Decoration_3D_Text_Create (name, o1, AnimI_Line_Color, 
			AnimI_Rxgroup_Label_Layer, OPC_NIL, OPC_NIL);
		Ovis_Decoration_Transparency_Set (text_ptr, AnimI_Line_Transparency);
		}
	
	FOUT;
	}

static void
anim_rxgroup_decrease (OvisT_Transmitter * tx_ptr, OvisT_Receiver * rx_ptr)
	{
	OvisT_Entity		* ent1_ptr;
	OvisT_Entity		* ent2_ptr;
	unsigned int		dec_index, dec_count;
	
	FIN (anim_rxgroup_decrease);

	ent1_ptr = Ovis_Transmitter_Entity_Get (tx_ptr);
	ent2_ptr = Ovis_Receiver_Entity_Get (rx_ptr);
	
	/* Find a line connecting transmitter to receiver */
	dec_count = Ovis_Entity_Attached_Decoration_Count (ent1_ptr);
	for (dec_index = 0; dec_index < dec_count; dec_index++)
		{
		OvisT_Decoration   	* line_ptr = Ovis_Entity_Attached_Decoration_Nth (ent1_ptr, dec_index);

		if (Ovis_Decoration_Type_Get (line_ptr) == OvisC_Decoration_3D_Line)
			{
			OvisT_3D_Position	o1;
			OvisT_3D_Position	o2;
			
			if (Ovis_3D_Line_Endpoints_Get (line_ptr, &o1, &o2) != OvisC_Compcode_Success)
				continue;

			if (o1.type != OvisC_Position_Attach_Entity ||
				o1.data.entity_ptr != ent1_ptr ||
				o2.type != OvisC_Position_Attach_Entity ||
				o2.data.entity_ptr != ent2_ptr)
				continue;

			/* See if this decoration only belongs to rxgroup lines layer */
			if (Ovis_Decoration_Parent_Layer_Count (line_ptr) == 1 &&
				Ovis_Decoration_Parent_Layer_Nth (line_ptr, 0) == AnimI_Rxgroup_Line_Layer)
				{
				/* This is the line we looking for. Remove. This will delete attached label (if any) */
				/* Actually, decrement the reference count (kept as state) and remove decoration if it is 0 */
				dec_index = (int) Ovis_Decoration_State_Get (line_ptr);
				if (!dec_index)
					Ovis_Decoration_Destroy (line_ptr);
				else
					Ovis_Decoration_State_Set (line_ptr, (void*)(dec_index-1));
				break;
				}
			}
		}

	
	FOUT;
	}


static OvisT_Wireless_Animation_Callbacks	AnimI_Wireless_Callbacks = 
	{
		{
		VOSC_NIL, /* tx init */
		VOSC_NIL, /* tx destroy */
		VOSC_NIL, /* rx init */
		VOSC_NIL, /* rx destroy */
		VOSC_NIL, /* xmit init */
		VOSC_NIL, /* xmit destroy */
		VOSC_NIL, /* rcpt init */
		VOSC_NIL, /* rcpt destroy */
		VOSC_NIL, /* xmit start */
		VOSC_NIL, /* xmit end */
		VOSC_NIL, /* rcpt start */
		VOSC_NIL  /* rcpt end */
		},
		{
		VOSC_NIL, /* rxgroup preset */
		VOSC_NIL, /* rxgroup postset */
		anim_rxgroup_increase, /* rxgroup increase */
		anim_rxgroup_decrease, /* rxgroup decrease */
		VOSC_NIL /* broadcast */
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
	void ovis_anim_rxgroup (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ovis_anim_rxgroup_init (int * init_block_ptr);
	void _op_ovis_anim_rxgroup_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ovis_anim_rxgroup_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ovis_anim_rxgroup_alloc (VosT_Obtype, int);
	void _op_ovis_anim_rxgroup_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ovis_anim_rxgroup (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ovis_anim_rxgroup ());

		{


		FSM_ENTER_NO_VARS ("ovis_anim_rxgroup")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "ovis_anim_rxgroup [init enter execs]")
				FSM_PROFILE_SECTION_IN ("ovis_anim_rxgroup [init enter execs]", state0_enter_exec)
				{
				if (Ovis_Network_Visualization_Is_Enabled (OPC_NIL) == OvisC_True)
					{
					Objid		selfid;
					int			i, count, trans;
				
					OvisT_Layer	* layer_ptr;
				
					// process model preferences
					selfid = op_id_self ();
				
					op_ima_obj_attr_get_color (selfid, "Line Color", &AnimI_Line_Color);
				
					op_ima_obj_attr_get_int32 (selfid, "Line Transparency", &trans);
					AnimI_Line_Transparency = trans;
					op_ima_obj_attr_get_int32 (selfid, "Line Thickness", &AnimI_Line_Thickness);
					op_ima_obj_attr_get_toggle (selfid, "Show Receiver Name Labels", &AnimI_Show_Rx_Labels);
				
					// create layers
					layer_ptr = Ovis_Layer_Create ("Radio Receiver Groups", OPC_NIL, Ovis_Root_Layer_Get (),
						OvisC_True, OPC_NIL, OPC_NIL);
				
					AnimI_Rxgroup_Line_Layer = Ovis_Layer_Create ("Potential Communication Lines", OPC_NIL, layer_ptr,
						OvisC_True, OPC_NIL, OPC_NIL);
				
					if (AnimI_Show_Rx_Labels)
						{
						AnimI_Rxgroup_Label_Layer = Ovis_Layer_Create ("Receiver Node Name Labels", OPC_NIL,
							layer_ptr, OvisC_True, OPC_NIL, OPC_NIL);
						}
				
					count = op_topo_object_count (OPC_OBJTYPE_RATXCH);
					for (i=0; i < count; i++)
						{
						Objid	txch_objid = op_topo_object (OPC_OBJTYPE_RATXCH, i);
						
						Ovis_Wireless_Transmitter_Animation_Enable (txch_objid, &AnimI_Wireless_Callbacks);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ovis_anim_rxgroup")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "ovis_anim_rxgroup [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_MISSING ("init")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ovis_anim_rxgroup")
		}
	}




void
_op_ovis_anim_rxgroup_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_ovis_anim_rxgroup_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ovis_anim_rxgroup_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ovis_anim_rxgroup_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ovis_anim_rxgroup_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ovis_anim_rxgroup)",
		sizeof (ovis_anim_rxgroup_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ovis_anim_rxgroup_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ovis_anim_rxgroup_state * ptr;
	FIN_MT (_op_ovis_anim_rxgroup_alloc (obtype))

	ptr = (ovis_anim_rxgroup_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ovis_anim_rxgroup [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ovis_anim_rxgroup_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{

	FIN_MT (_op_ovis_anim_rxgroup_svar (gen_ptr, var_name, var_p_ptr))

	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

