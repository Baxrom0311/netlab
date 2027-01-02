/* PROVENANCE: the reference's own process model 3dnv_examples/ovis_anim_comm_graph.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m ovis_anim_comm_graph -mod_dirs C:\Users\Docker\nlgen_pr
 * (14367 bytes, 474 lines as generated; sha256 bd511df98516df04198cdfb64389ec43fab6fbb70eb623ff51a9cffce1f71ad1).
 * The installation ships this model as a .pr.m only. Manifest row: model `ovis_anim_comm_graph` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: ovis_anim_comm_graph.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ovis_anim_comm_graph_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A3E 6B2B1A3E 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include "opnet.h"
#include "prg_bin_hash.h"
#include "ovis.h"
#include "ovis_transmission_anim.h"

typedef struct
	{
	Evhandle		destroy_line_evh;
	OpT_uInt64		hash_key;
	} AnimT_Comm_Graph_State;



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
	} ovis_anim_comm_graph_state;


/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ovis_anim_comm_graph_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ovis_anim_comm_graph_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static double 					AnimI_Line_Persistence_Time;
static unsigned char			AnimI_Line_Thickness;
static PrgT_Color				AnimI_Line_Color;
static unsigned int				AnimI_Line_Transparency;
static OvisT_Layer *			AnimI_Top_Layer;
static PrgT_Bin_Hash_Table * 	AnimI_Htable_Ptr;
static Pmohandle				AnimI_Comm_Graph_State_Pmh;

static void
anim_line_state_destroy (OvisT_Decoration * dec_ptr, void * v_state_ptr)
	{
	AnimT_Comm_Graph_State	* state_ptr = (AnimT_Comm_Graph_State *) v_state_ptr;
	
	FIN (anim_line_state_destroy);
	
	prg_bin_hash_table_item_remove (AnimI_Htable_Ptr, &state_ptr->hash_key);
	prg_mem_free (state_ptr);
		
	FOUT;
	}

static void
anim_line_destroy (void * v_line_ptr, int code)
	{	
	FIN (anim_line_destroy);
	
	Ovis_Decoration_Destroy ((OvisT_3D_Line *)v_line_ptr);

	FOUT;
	}

static void
anim_rcpt_start (OvisT_Reception * rcpt_ptr)
	{
	OvisT_Entity *					tx_ent;
	OvisT_Entity *					rx_ent;
	Objid							from_id, to_id;
	OpT_uInt64						key, tmp;
	AnimT_Comm_Graph_State *		state_ptr;
	void *							dont_care;
	OvisT_3D_Position 				from_pos, to_pos;
	OvisT_3D_Line *					line_ptr;
	double							time_val;

	/* First bit has arrived from a transmitter. 	*/
	FIN (anim_rcpt_start);
			
	tx_ent = Ovis_Transmitter_Entity_Get (
		Ovis_Transmission_Transmitter_Get (
			Ovis_Reception_Transmission_Get (rcpt_ptr)));
	rx_ent = Ovis_Receiver_Entity_Get (Ovis_Reception_Receiver_Get (rcpt_ptr));
	
	if (tx_ent == rx_ent)
		FOUT;
	
	from_id = Ovis_Entity_Objid_Get (tx_ent);
	to_id = Ovis_Entity_Objid_Get (rx_ent);
	
	key = (OpT_uInt64) from_id;
	key <<= 32;
	tmp = (OpT_uInt64) to_id;
	key |= tmp;
	
	time_val = op_sim_time () + AnimI_Line_Persistence_Time;
	line_ptr = (OvisT_3D_Line *) prg_bin_hash_table_item_get (AnimI_Htable_Ptr, &key);
	
	if (line_ptr)
		{
		state_ptr = (AnimT_Comm_Graph_State *) Ovis_Decoration_State_Get (line_ptr);
		op_ev_cancel (state_ptr->destroy_line_evh);
		state_ptr->destroy_line_evh = 
			op_intrpt_schedule_call (time_val, 0, anim_line_destroy, line_ptr);
		}
	else
		{		
		state_ptr = (AnimT_Comm_Graph_State *) prg_pmo_alloc (AnimI_Comm_Graph_State_Pmh);
		Ovis_3D_Position_Entity_Set (&from_pos, tx_ent);
		Ovis_3D_Position_Entity_Set (&to_pos, rx_ent);
		line_ptr = Ovis_Decoration_3D_Line_Create (from_pos, to_pos, AnimI_Line_Color, 
			AnimI_Line_Thickness, AnimI_Top_Layer, anim_line_state_destroy, state_ptr);
		Ovis_Decoration_Transparency_Set (line_ptr, AnimI_Line_Transparency);
		/* Add make the line shown above terrain instead of through it */
		Ovis_3D_Line_Draw_Mode_Set (line_ptr, OvisC_3D_Line_Draw_Mode_Projected);
		/* The line will persist for 'time_val' after which it will be destroyed */
		state_ptr->destroy_line_evh = 
		op_intrpt_schedule_call (time_val, 0, anim_line_destroy, line_ptr);
		state_ptr->hash_key = key;
		prg_bin_hash_table_item_insert (AnimI_Htable_Ptr, &state_ptr->hash_key, 
			(void *) line_ptr, &dont_care);
		}
		
	FOUT;
	}

static OvisT_Wireless_Animation_Callbacks	AnimI_Wireless_Callbacks =
	{
		{
		PRGC_NIL, 					/* tx init 			*/
		PRGC_NIL, 					/* tx destroy 		*/
		PRGC_NIL,			 		/* rx init 			*/
		PRGC_NIL,			 		/* rx destroy 		*/
		PRGC_NIL,			 		/* xmit init 		*/
		PRGC_NIL,				 	/* xmit destroy 	*/
		PRGC_NIL, 					/* rcpt init 		*/
		PRGC_NIL, 					/* rcpt destroy 	*/
		PRGC_NIL,			 		/* xmit start 		*/
		PRGC_NIL, 					/* xmit end 		*/
		anim_rcpt_start,	 		/* rcpt start 		*/
		PRGC_NIL, 					/* rcpt end 		*/
		},
		{
		PRGC_NIL, 					/* rxgroup preset 	*/
		PRGC_NIL, 					/* rxgroup postset 	*/
		PRGC_NIL, 					/* rxgroup increase */
		PRGC_NIL, 					/* rxgroup decrease */
		PRGC_NIL 					/* broadcast 		*/
		}
	};

static OvisT_Bus_Animation_Callbacks 	AnimI_Bus_Callbacks = 
	{
		{
		PRGC_NIL, 					/* tx init 			*/
		PRGC_NIL, 					/* tx destroy 		*/
		PRGC_NIL,			 		/* rx init 			*/
		PRGC_NIL,			 		/* rx destroy 		*/
		PRGC_NIL,			 		/* xmit init 		*/
		PRGC_NIL,				 	/* xmit destroy 	*/
		PRGC_NIL, 					/* rcpt init 		*/
		PRGC_NIL, 					/* rcpt destroy 	*/
		PRGC_NIL,			 		/* xmit start 		*/
		PRGC_NIL, 					/* xmit end 		*/
		anim_rcpt_start,	 		/* rcpt start 		*/
		PRGC_NIL, 					/* rcpt end 		*/
		},
		{
		PRGC_NIL 					/* broadcast 		*/
		}
	};

static OvisT_Ptpt_Link_Animation_Callbacks	AnimI_Ptpt_Link_Callbacks = 
	{
		{
		PRGC_NIL, 					/* tx init 			*/
		PRGC_NIL, 					/* tx destroy 		*/
		PRGC_NIL,			 		/* rx init 			*/
		PRGC_NIL,			 		/* rx destroy 		*/
		PRGC_NIL,			 		/* xmit init 		*/
		PRGC_NIL,				 	/* xmit destroy 	*/
		PRGC_NIL, 					/* rcpt init 		*/
		PRGC_NIL, 					/* rcpt destroy 	*/
		PRGC_NIL,			 		/* xmit start 		*/
		PRGC_NIL, 					/* xmit end 		*/
		anim_rcpt_start,	 		/* rcpt start 		*/
		PRGC_NIL, 					/* rcpt end 		*/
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
	void ovis_anim_comm_graph (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ovis_anim_comm_graph_init (int * init_block_ptr);
	void _op_ovis_anim_comm_graph_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ovis_anim_comm_graph_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ovis_anim_comm_graph_alloc (VosT_Obtype, int);
	void _op_ovis_anim_comm_graph_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ovis_anim_comm_graph (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ovis_anim_comm_graph ());

		{


		FSM_ENTER_NO_VARS ("ovis_anim_comm_graph")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "ovis_anim_comm_graph [init enter execs]")
				FSM_PROFILE_SECTION_IN ("ovis_anim_comm_graph [init enter execs]", state0_enter_exec)
				{
				/* If 3D animations are enabled, perform appropriate initialization. */
				if (Ovis_Network_Visualization_Is_Enabled (OPC_NIL) == OvisC_True)
					{
					int 					count, i, trans, track;
					Objid					txch_id, self_id, node_id;
					char					layer_name [512];
					OvisT_Layer *			entity_sphere_layer;
					PrgT_Color				entity_sphere_white_color;
					OvisT_Entity *			entity;
					OvisT_3D_Position		entity_sphere_pos;
					OvisT_3D_Decoration *	entity_sphere_dec;
					double					sphere_diameter;
				
					self_id = op_id_self ();
					op_ima_obj_attr_get_str (self_id, "Layer Name", 512, layer_name);
					op_ima_obj_attr_get_dbl (self_id, "Line Persistence Time", &AnimI_Line_Persistence_Time);
					op_ima_obj_attr_get_int32 (self_id, "Line Thickness", &i);
					AnimI_Line_Thickness = i & 0xFF;
					op_ima_obj_attr_get_color (self_id, "Line Color", &AnimI_Line_Color);
					op_ima_obj_attr_get_int32 (self_id, "Line Transparency", &trans);
					AnimI_Line_Transparency = trans;
					op_ima_obj_attr_get_dbl (self_id, "Sphere Diameter", &sphere_diameter);
					
					AnimI_Htable_Ptr = prg_bin_hash_table_create (10, sizeof (OpT_uInt64));
					AnimI_Comm_Graph_State_Pmh = prg_pmo_define ("Communication Graph Animation Line State", 
						sizeof (AnimT_Comm_Graph_State), 10);
											 
					AnimI_Top_Layer = Ovis_Layer_Create (layer_name, OPC_NIL, 
						Ovis_Root_Layer_Get (), OvisC_True, OPC_NIL, OPC_NIL);
				
					/* Since this is going to be looked at mostly from above, it will be	*/
					/* tricky to see the individual nodes.  To help, we place translucent 	*/
					/* 3D spheres attached to each node. These can be hidden in the 		*/
					/* Visualizer via the layers.											*/	
					entity_sphere_layer = Ovis_Layer_Create ("Entity spheres", OPC_NIL,
						AnimI_Top_Layer, OvisC_True, OPC_NIL, OPC_NIL);
					entity_sphere_white_color = prg_color_from_string ("white");
					
					/* Iterate and attach 3D spheres to each node that has a mapped entity. */
					count = op_topo_object_count (OPC_OBJMTYPE_NODE);
					for (i = 0; i < count; i++)
						{
						node_id = op_topo_object (OPC_OBJMTYPE_NODE, i);
						entity = Ovis_Entity_From_Objid_Get (node_id, OVISC_ENTITY_FROM_SITE_ONLY);
						
						if (entity)
							{
							Ovis_3D_Position_Entity_Set (&entity_sphere_pos, entity);
							entity_sphere_dec = Ovis_Decoration_3D_Sphere_Create (entity_sphere_pos, 
								sphere_diameter, sphere_diameter, sphere_diameter, 
								entity_sphere_white_color, OvisC_True, entity_sphere_layer, 
								OPC_NIL, OPC_NIL);
							Ovis_Decoration_Transparency_Set (entity_sphere_dec, 50);
							}		
						}
					
					/* Iterate through each txch and set 3D animation callbacks. */
					op_ima_obj_attr_get_toggle (self_id, "Include Wireless Communications", &track);
					if (track)
						{
						count = op_topo_object_count (OPC_OBJTYPE_RATXCH);
						for (i=0; i < count; i++)
							{
							txch_id = op_topo_object (OPC_OBJTYPE_RATXCH, i);	
							Ovis_Wireless_Transmitter_Animation_Enable (txch_id, &AnimI_Wireless_Callbacks); 
							}
						}
				
					op_ima_obj_attr_get_toggle (self_id, "Include Bus Communications", &track);
					if (track)
						{
						count = op_topo_object_count (OPC_OBJTYPE_BUTXCH);
						for (i=0; i < count; i++)
							{	
							txch_id = op_topo_object (OPC_OBJTYPE_BUTXCH, i);	
							Ovis_Bus_Transmitter_Animation_Enable (txch_id, &AnimI_Bus_Callbacks);
							}
						}
				
					op_ima_obj_attr_get_toggle (self_id, "Include Point-to-point Communications", &track);
					if (track)
						{
						count = op_topo_object_count (OPC_OBJTYPE_PTTXCH);	
						for (i=0; i < count; i++)
							{
							txch_id = op_topo_object (OPC_OBJTYPE_PTTXCH, i);	
							Ovis_Ptpt_Link_Transmitter_Animation_Enable (txch_id, &AnimI_Ptpt_Link_Callbacks);
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ovis_anim_comm_graph")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "ovis_anim_comm_graph [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_MISSING ("init")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ovis_anim_comm_graph")
		}
	}




void
_op_ovis_anim_comm_graph_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_ovis_anim_comm_graph_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ovis_anim_comm_graph_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ovis_anim_comm_graph_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ovis_anim_comm_graph_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ovis_anim_comm_graph)",
		sizeof (ovis_anim_comm_graph_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ovis_anim_comm_graph_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ovis_anim_comm_graph_state * ptr;
	FIN_MT (_op_ovis_anim_comm_graph_alloc (obtype))

	ptr = (ovis_anim_comm_graph_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ovis_anim_comm_graph [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ovis_anim_comm_graph_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{

	FIN_MT (_op_ovis_anim_comm_graph_svar (gen_ptr, var_name, var_p_ptr))

	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

