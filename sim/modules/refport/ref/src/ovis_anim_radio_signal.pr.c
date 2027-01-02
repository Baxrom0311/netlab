/* PROVENANCE: the reference's own process model 3dnv_examples/ovis_anim_radio_signal.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m ovis_anim_radio_signal -mod_dirs C:\Users\Docker\nlgen_pr
 * (13929 bytes, 512 lines as generated; sha256 7291d3a6aab6bfda2f009b6b29ebe33c66b0ee337fa470d3070486ea42ec398b).
 * The installation ships this model as a .pr.m only. Manifest row: model `ovis_anim_radio_signal` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: ovis_anim_radio_signal.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ovis_anim_radio_signal_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A46 6B2B1A46 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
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
	} ovis_anim_radio_signal_state;


/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ovis_anim_radio_signal_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ovis_anim_radio_signal_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif


/* receiver channel state */
typedef struct AnimT_Rx_State
	{
	OvisT_Decoration	* sphere_ptr;
	List				rcpt_list;		/* currently active receptions */
	
	} AnimT_Rx_State;

static double			AnimI_Tx_Sphere_Radius;
static double			AnimI_Rx_Sphere_Radius;

static PrgT_Color		AnimI_Tx_Sphere_Color;
static unsigned char 	AnimI_Tx_Sphere_Transparency;
static PrgT_Color		AnimI_Rx_Sphere_Min_Color;
static PrgT_Color		AnimI_Rx_Sphere_Max_Color;
static unsigned char 	AnimI_Rx_Sphere_Transparency;

static double			AnimI_Rx_Min_Noise;
static double			AnimI_Rx_Max_Noise;

static OvisT_Layer	* 	AnimI_Tx_Layer_Ptr;
static OvisT_Layer	* 	AnimI_Rx_Layer_Ptr;

static void *
anim_rx_init (OvisT_Receiver * rx_ptr)
	{
	AnimT_Rx_State		* state_ptr;
	static Pmohandle	pmo = 0;
	
	FIN (anim_rx_init);

	/* No animation if radius is 0 */
	if (AnimI_Rx_Sphere_Radius == 0)
		FRET (VOSC_NIL);

	if (!pmo)
		{
		pmo = prg_pmo_define ("Signal Strength Animation State", sizeof (AnimT_Rx_State), 10);
		}

	state_ptr = (AnimT_Rx_State *) prg_pmo_alloc (pmo);
	
	FRET (state_ptr);
	}

static void
anim_rx_destroy (OvisT_Receiver * rx_ptr, void * vstate_ptr)
	{
	AnimT_Rx_State		* state_ptr = (AnimT_Rx_State *) vstate_ptr;
	
	FIN (anim_rx_destroy);

	if (state_ptr)
		{
		if (state_ptr->sphere_ptr)
			{
			Ovis_Decoration_Destroy (state_ptr->sphere_ptr);
			}

		prg_mem_free (state_ptr);
		}
	
	FOUT;
	}

static void
anim_rx_sphere_update (AnimT_Rx_State * state_ptr)
	{	
	FIN (anim_rx_sphere_update);
	
	if (prg_list_size (&state_ptr->rcpt_list) == 0)
		{
		Ovis_Decoration_Destroy (state_ptr->sphere_ptr);
		state_ptr->sphere_ptr = OPC_NIL;
		}
	else
		{
		Packet			* pkptr;
		PrgT_Color		color;
		double			ratio;
		double			noise;
		double			h1, l1, s1, h2, l2, s2;
		
		OvisT_Reception * rcpt_ptr = (OvisT_Reception *) prg_list_access (&state_ptr->rcpt_list, 0);
		
		pkptr = Ovis_Reception_Packet_Get (rcpt_ptr);
		noise = op_td_get_dbl (pkptr, OPC_TDA_RA_NOISE_ACCUM);
		
		ratio = (noise - AnimI_Rx_Min_Noise) / (AnimI_Rx_Max_Noise - AnimI_Rx_Min_Noise);
		if (ratio < 0)
			ratio = 0;
		else if (ratio > 1)
			ratio = 1;
		
		prg_color_to_hls (AnimI_Rx_Sphere_Min_Color, &h1, &l1, &s1);
		prg_color_to_hls (AnimI_Rx_Sphere_Max_Color, &h2, &l2, &s2);
		
		color = prg_color_from_hls (
			h1 + (h2 - h1) * ratio,
			l1 + (l2 - l1) * ratio,
			s1 + (s2 - s1) * ratio);
				
		if (!state_ptr->sphere_ptr)
			{
			OvisT_3D_Position	pos;
			OvisT_Entity * 		entity_ptr = 
				Ovis_Receiver_Entity_Get (Ovis_Reception_Receiver_Get (rcpt_ptr));
			pos.type = OvisC_Position_Attach_Entity;
			pos.data.entity_ptr = entity_ptr;

			state_ptr->sphere_ptr = Ovis_Decoration_3D_Sphere_Create (pos,
				AnimI_Rx_Sphere_Radius, AnimI_Rx_Sphere_Radius, AnimI_Rx_Sphere_Radius,
				color, OvisC_False, AnimI_Rx_Layer_Ptr, VOSC_NIL, VOSC_NIL);
			Ovis_Decoration_Transparency_Set (state_ptr->sphere_ptr,
				AnimI_Rx_Sphere_Transparency);
			}
		else
			{
			Ovis_Decoration_Color_Set (state_ptr->sphere_ptr, color);
			}
		}
		
	FOUT;
	}

static void 
anim_rcpt_destroy (OvisT_Reception * rcpt_ptr, OvisT_Xmit_Stage stage, void * vstate_ptr)
	{
	AnimT_Rx_State		* state_ptr;
	PrgT_List_Cell		* cell_ptr;
	
	FIN (anim_rcpt_destroy);

	state_ptr = (AnimT_Rx_State *) Ovis_Receiver_State_Get (Ovis_Reception_Receiver_Get (rcpt_ptr));
	if (!state_ptr)
		FOUT;

	// yank this reception from active receptions list
	for (cell_ptr = prg_list_head_cell_get (&state_ptr->rcpt_list); cell_ptr; cell_ptr = prg_list_cell_next_get (cell_ptr))
		{
		if (prg_list_cell_data_get (cell_ptr) == rcpt_ptr)
			{
			prg_list_cell_remove (&state_ptr->rcpt_list, cell_ptr);
			break;
			}
		}
	
	// Update sphere color with new noise level
	anim_rx_sphere_update (state_ptr);
	
	FOUT;
	}

static void
anim_xmit_start (OvisT_Transmission * xmit_ptr, Packet * source_packet_ptr)
	{
	OvisT_Decoration 	* sphere_ptr;
	OvisT_3D_Position	pos;
	OvisT_Entity		* entity_ptr;
	
	/* Create a sphere surrounding transmitter node for the duration of transmission */
	FIN (anim_xmit_start);

	if (AnimI_Tx_Sphere_Radius == 0)
		FOUT;

	entity_ptr = Ovis_Transmitter_Entity_Get (Ovis_Transmission_Transmitter_Get (xmit_ptr));
	pos.type = OvisC_Position_Attach_Entity;
	pos.data.entity_ptr = entity_ptr;

	sphere_ptr = Ovis_Decoration_3D_Sphere_Create (pos,
		AnimI_Tx_Sphere_Radius, AnimI_Tx_Sphere_Radius, AnimI_Tx_Sphere_Radius,
		AnimI_Tx_Sphere_Color, OvisC_False, AnimI_Tx_Layer_Ptr, VOSC_NIL, VOSC_NIL);
	Ovis_Decoration_Transparency_Set (sphere_ptr, AnimI_Tx_Sphere_Transparency);

	Ovis_Transmission_State_Set (xmit_ptr, sphere_ptr);
	
	FOUT;
	}

static void
anim_xmit_end (OvisT_Transmission * xmit_ptr)
	{
	OvisT_Decoration 	* sphere_ptr;
	
	/* Remove a sphere placed around transmitter node at the beginning of transmission */
	FIN (anim_xmit_end);

	sphere_ptr = (OvisT_Decoration *) Ovis_Transmission_State_Get (xmit_ptr);
	if (sphere_ptr)
		{
		Ovis_Decoration_Destroy (sphere_ptr);
		}
	
	FOUT;
	}

static void
anim_rcpt_start (OvisT_Reception * rcpt_ptr)
	{
	AnimT_Rx_State		* state_ptr;
	
	FIN (anim_rcpt_start);

	state_ptr = (AnimT_Rx_State *) Ovis_Receiver_State_Get (Ovis_Reception_Receiver_Get (rcpt_ptr));
	if (!state_ptr)
		FOUT;
	
	/* Append reception to the active receptions list & update sphere around the receiver's node */
	prg_list_insert (&state_ptr->rcpt_list, rcpt_ptr, PRGC_LISTPOS_TAIL);
	anim_rx_sphere_update (state_ptr);
	
	FOUT;
	}


static OvisT_Wireless_Animation_Callbacks	AnimI_Wireless_Callbacks = 
	{
		{
		VOSC_NIL, /* tx init */
		VOSC_NIL, /* tx destroy */
		anim_rx_init, /* rx init */
		anim_rx_destroy, /* rx destroy */
		VOSC_NIL, /* xmit init */
		VOSC_NIL, /* xmit destroy */
		VOSC_NIL, /* rcpt init */
		anim_rcpt_destroy, /* rcpt destroy */
		anim_xmit_start, /* xmit start */
		anim_xmit_end, /* xmit end */
		anim_rcpt_start, /* rcpt start */
		VOSC_NIL  /* rcpt end */
		},
		{
		VOSC_NIL, /* rxgroup preset */
		VOSC_NIL, /* rxgroup postset */
		VOSC_NIL, /* rxgroup increase */
		VOSC_NIL, /* rxgroup decrease */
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
	void ovis_anim_radio_signal (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ovis_anim_radio_signal_init (int * init_block_ptr);
	void _op_ovis_anim_radio_signal_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ovis_anim_radio_signal_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ovis_anim_radio_signal_alloc (VosT_Obtype, int);
	void _op_ovis_anim_radio_signal_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ovis_anim_radio_signal (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ovis_anim_radio_signal ());

		{


		FSM_ENTER_NO_VARS ("ovis_anim_radio_signal")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "ovis_anim_radio_signal [init enter execs]")
				FSM_PROFILE_SECTION_IN ("ovis_anim_radio_signal [init enter execs]", state0_enter_exec)
				{
				if (Ovis_Network_Visualization_Is_Enabled (OPC_NIL) == OvisC_True)
					{
					Objid	selfid = op_id_self ();
					int		trans;
				
					/* Read attributes */
					op_ima_obj_attr_get_dbl (selfid, "Transmitter Sphere Radius", &AnimI_Tx_Sphere_Radius);
					op_ima_obj_attr_get_dbl (selfid, "Receiver Sphere Radius", &AnimI_Rx_Sphere_Radius);
				
					op_ima_obj_attr_get_color (selfid, "Transmitter Sphere Color", &AnimI_Tx_Sphere_Color);
					op_ima_obj_attr_get_int32 (selfid, "Transmitter Sphere Transparency", &trans);
					AnimI_Tx_Sphere_Transparency = trans;
				
					op_ima_obj_attr_get_color (selfid, "Receiver Min Noise Color", &AnimI_Rx_Sphere_Min_Color);
					op_ima_obj_attr_get_color (selfid, "Receiver Max Noise Color", &AnimI_Rx_Sphere_Max_Color);
					op_ima_obj_attr_get_int32 (selfid, "Receiver Sphere Transparency", &trans);
					AnimI_Rx_Sphere_Transparency = trans;
				
					op_ima_obj_attr_get_dbl (selfid, "Receiver Min Noise", &AnimI_Rx_Min_Noise);
					op_ima_obj_attr_get_dbl (selfid, "Receiver Max Noise", &AnimI_Rx_Max_Noise);
				
					/* Create layers and enable animation if necessary */
					if (AnimI_Tx_Sphere_Radius != 0 || AnimI_Rx_Sphere_Radius != 0)
						{
						OvisT_Layer	* layer_ptr;
						int			i, count;
						
						layer_ptr = Ovis_Layer_Create ("Radio Signal", VOSC_NIL, Ovis_Root_Layer_Get (), 
							OvisC_True, OPC_NIL, OPC_NIL);
						
						if (AnimI_Tx_Sphere_Radius != 0)
							{
							AnimI_Tx_Layer_Ptr = Ovis_Layer_Create ("Transmission", OPC_NIL, layer_ptr,
								OvisC_True, OPC_NIL, OPC_NIL);
							}
				
						if (AnimI_Rx_Sphere_Radius != 0)
							{
							AnimI_Rx_Layer_Ptr = Ovis_Layer_Create ("Reception", OPC_NIL, layer_ptr,
								OvisC_True, OPC_NIL, OPC_NIL);
							}
				
						count = op_topo_object_count (OPC_OBJTYPE_RATXCH);
						for (i=0; i < count; i++)
							{
							Objid	txch_objid = op_topo_object (OPC_OBJTYPE_RATXCH, i);
						
							Ovis_Wireless_Transmitter_Animation_Enable (txch_objid, &AnimI_Wireless_Callbacks);
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ovis_anim_radio_signal")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "ovis_anim_radio_signal [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_MISSING ("init")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ovis_anim_radio_signal")
		}
	}




void
_op_ovis_anim_radio_signal_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_ovis_anim_radio_signal_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ovis_anim_radio_signal_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ovis_anim_radio_signal_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ovis_anim_radio_signal_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ovis_anim_radio_signal)",
		sizeof (ovis_anim_radio_signal_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ovis_anim_radio_signal_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ovis_anim_radio_signal_state * ptr;
	FIN_MT (_op_ovis_anim_radio_signal_alloc (obtype))

	ptr = (ovis_anim_radio_signal_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ovis_anim_radio_signal [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ovis_anim_radio_signal_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{

	FIN_MT (_op_ovis_anim_radio_signal_svar (gen_ptr, var_name, var_p_ptr))

	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

