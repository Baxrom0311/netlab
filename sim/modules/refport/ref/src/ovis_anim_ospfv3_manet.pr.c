/* PROVENANCE: the reference's own process model 3dnv_examples/ovis_anim_ospfv3_manet.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m ovis_anim_ospfv3_manet -mod_dirs C:\Users\Docker\nlgen_pr
 * (38996 bytes, 1039 lines as generated; sha256 ba1a76036182c29799f2f9f3e8e5ce3bb210b8588b02071b522101f8bdaeb2bf).
 * The installation ships this model as a .pr.m only. Manifest row: model `ovis_anim_ospfv3_manet` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: ovis_anim_ospfv3_manet.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ovis_anim_ospfv3_manet_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A40 6B2B1A40 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include "opnet.h"
#include "prg_bin_hash.h"
#include "ovis.h"
#include "ovis_transmission_anim.h"
#include "ovis_anim_ospfv3_manet_support.h"

#define UPDATE (op_intrpt_type () == OPC_INTRPT_REMOTE)

static OvisT_Layer *			AnimI_Ospfv3_Manet_Top_Layer = OPC_NIL;
static PrgT_Bin_Hash_Table * 	AnimI_Ospfv3_Manet_Area_Info_Htable_Ptr = OPC_NIL;
static PrgT_Bin_Hash_Table * 	AnimI_Ospfv3_Manet_Interface_Info_Htable_Ptr = OPC_NIL;
static Pmohandle				AnimI_Ospfv3_Manet_Area_Info_Pmh = OPC_PMO_INVALID;
static Pmohandle				AnimI_Ospfv3_Manet_Interface_Info_Pmh = OPC_PMO_INVALID;
static Pmohandle				AnimI_Ospfv3_Manet_Adjacency_Info_Pmh = OPC_PMO_INVALID;

/* 3 types of interfaces. Interface type is index into the array. */
/* AnimT_Ospfv3_Manet_Interface_Status specifies the interface type. */
static PrgT_Color				AnimI_Ospfv3_Manet_Interface_Color[3];
static unsigned char			AnimI_Ospfv3_Manet_Interface_Transparency [3];

/* 2 types of adjacencies. Adjacency type is index into the array. */
/* AnimT_Ospfv3_Manet_Adjacency_Type specifies the adjacency type. */
static PrgT_Color				AnimI_Ospfv3_Manet_Adjacency_Color[2];
static unsigned char			AnimI_Ospfv3_Manet_Adjacency_Transparency [2];

/* 2 values of thickness based on adjacency type. */
static unsigned char			AnimI_Ospfv3_Manet_Adjacency_Thickness [2];

/* Diameter of the interface spheres. */
static double 					AnimI_Ospfv3_Manet_Interface_Diameter;

typedef enum AnimT_Ospfv3_Manet_Adjacency_Type
	{
	AnimC_Ospfv3_Manet_Adjacency_Type_Other = 0, 
	AnimC_Ospfv3_Manet_Adjacency_Type_MDR = 1
	}AnimT_Ospfv3_Manet_Adjacency_Type;

typedef struct AnimT_Ospfv3_Manet_Adjacency_Info
	{
	OvisT_3D_Line								* line_ptr;
	Objid 										node_id;
	int											remove;
	}AnimT_Ospfv3_Manet_Adjacency_Info;

typedef struct AnimT_Ospfv3_Manet_Interface_Info
	{
	OvisT_3D_Sphere								* sphere_ptr;
	PrgT_Bin_Hash_Table							* in_adjacency_htptr;
	PrgT_Bin_Hash_Table							* out_adjacency_htptr;	
	OspfT_Area_Id								area_id;
	Objid										node_id;
	AnimT_Ospfv3_Manet_Interface_Status			status;
	}AnimT_Ospfv3_Manet_Interface_Info;

typedef struct AnimT_Ospfv3_Manet_Area_Info
	{
	OvisT_Layer									* area_layer_ptr;
	OvisT_Layer									* all_interfaces_layer_ptr;
	OvisT_Layer									* mdr_interfaces_layer_ptr;	
	}AnimT_Ospfv3_Manet_Area_Info;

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
	} ovis_anim_ospfv3_manet_state;


/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ovis_anim_ospfv3_manet_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ovis_anim_ospfv3_manet_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static AnimT_Ospfv3_Manet_Interface_Info *
anim_ospfv3_manet_interface_info_create (void)
	{
	AnimT_Ospfv3_Manet_Interface_Info 			* ret_info_ptr;
	
	FIN (anim_ospfv3_manet_interface_info_create);
	
	ret_info_ptr = (AnimT_Ospfv3_Manet_Interface_Info *)
		prg_pmo_alloc (AnimI_Ospfv3_Manet_Interface_Info_Pmh);
	
	ret_info_ptr->in_adjacency_htptr = prg_bin_hash_table_create (5, sizeof (Objid));
	ret_info_ptr->out_adjacency_htptr = prg_bin_hash_table_create (5, sizeof (Objid));

	FRET (ret_info_ptr);
	}

static void 
anim_ospfv3_manet_interface_adjacency_update (AnimT_Ospfv3_Manet_Area_Info *area_info_ptr, 
	OvisT_Entity *src_entity_ptr, 
	AnimT_Ospfv3_Manet_Interface_Info * src_intf_info_ptr,
	AnimT_Ospfv3_Manet_Interface_Status src_intf_prev_status, 
	PrgT_List * adjacency_list_ptr)
	{
	OvisT_Entity 							* dst_entity_ptr;
	AnimT_Ospfv3_Manet_Interface_Info		* dst_intf_info_ptr;
	AnimT_Ospfv3_Manet_Adjacency_Info		* in_adjacency_info_ptr;
	AnimT_Ospfv3_Manet_Adjacency_Info		* out_adjacency_info_ptr;
	OvisT_3D_Line 							* line_ptr;
	PrgT_List								* src_out_adjacency_lptr;
	PrgT_List								* src_in_adjacency_lptr;
	PrgT_List_Cell							* cell_ptr;
	void									* dont_care;
	Objid									dst_id;
	OpT_uInt64								dst_intf_key, tmp;
	OvisT_3D_Position 						from_pos, to_pos;
	AnimT_Ospfv3_Manet_Adjacency_Type		adjacency_type = AnimC_Ospfv3_Manet_Adjacency_Type_Other;
	int										in_adjacency_update_needed = OPC_FALSE;
	int										adjacency_type_determine;
	PrgT_Color								adj_color;
	
	FIN (anim_ospfv3_manet_interface_adjacency_update);
	
	/* Take care of updating adjacency type of src's in adjacency according to	*/
	/* src prev and current interface status. */
	if (src_intf_info_ptr->status != src_intf_prev_status)
		{
		if (src_intf_prev_status == AnimC_Ospfv3_Manet_Interface_MDR_other)
			{
			/* If prev status is other and current status in MDR/BMDR, 		*/
			/* adjacency type depends on dst interface's current status.	*/
			adjacency_type_determine = OPC_TRUE;
			in_adjacency_update_needed = OPC_TRUE;
			}
		else 
			{
			/* If prev status is NOT other (MDR/BMDR) and current status is		*/
			/* other, in adjacency type should be updated to other irrespective	*/
			/* of dst interface's status. */
			if (src_intf_info_ptr->status == AnimC_Ospfv3_Manet_Interface_MDR_other)
				{
				adjacency_type_determine = OPC_FALSE;
				in_adjacency_update_needed = OPC_TRUE;
				}
			}
			
		}
	
	if (in_adjacency_update_needed == OPC_TRUE)
		{
		src_in_adjacency_lptr = 
			prg_bin_hash_table_item_list_get (src_intf_info_ptr->in_adjacency_htptr);
	
		for (cell_ptr = prg_list_head_cell_get (src_in_adjacency_lptr);
			 cell_ptr;
			 cell_ptr = prg_list_cell_next_get (cell_ptr))				
			{
			in_adjacency_info_ptr = (AnimT_Ospfv3_Manet_Adjacency_Info *)
				prg_list_cell_data_get (cell_ptr);
			
			if (adjacency_type_determine == OPC_TRUE)
				{
				/* Determine correct adjacency type based on dst interface status. */
				dst_intf_key = tmp = 0;
				dst_intf_key = (OpT_uInt64) src_intf_info_ptr->area_id;
				dst_intf_key <<= 32;
				tmp = (OpT_uInt64) in_adjacency_info_ptr->node_id;
				dst_intf_key |= tmp;
				
				dst_intf_info_ptr = (AnimT_Ospfv3_Manet_Interface_Info *) 
					prg_bin_hash_table_item_get (AnimI_Ospfv3_Manet_Interface_Info_Htable_Ptr, 
						&dst_intf_key);
				
				if (dst_intf_info_ptr->status == AnimC_Ospfv3_Manet_Interface_MDR_other || 
					src_intf_info_ptr->status == AnimC_Ospfv3_Manet_Interface_MDR_other)
					adjacency_type = AnimC_Ospfv3_Manet_Adjacency_Type_Other;
				else
					adjacency_type = AnimC_Ospfv3_Manet_Adjacency_Type_MDR;
				}
			
			/* Set the src's in adjacency color and thickness. */
			/* Get the previous color and infer the adjacency type. */
			Ovis_Decoration_Color_Get (in_adjacency_info_ptr->line_ptr, &adj_color);
			if (adj_color != AnimI_Ospfv3_Manet_Adjacency_Color[adjacency_type])
				{
				Ovis_Decoration_Color_Set (in_adjacency_info_ptr->line_ptr, 
					AnimI_Ospfv3_Manet_Adjacency_Color[adjacency_type]);
				Ovis_Line_Thickness_Set (in_adjacency_info_ptr->line_ptr,
					AnimI_Ospfv3_Manet_Adjacency_Thickness[adjacency_type]);
				
				if (adjacency_type == AnimC_Ospfv3_Manet_Adjacency_Type_MDR)
					{
					/* Adjacency became a MDR-adjacency. Add it to the MDR interfaces layer too. */
					Ovis_Layer_Decoration_Add (area_info_ptr->mdr_interfaces_layer_ptr, 
						in_adjacency_info_ptr->line_ptr);
					}
				else
					{
					/* Adjacency became an normal-adjacency. Remove it from the MDR interfaces layer. */
					Ovis_Layer_Decoration_Remove (area_info_ptr->mdr_interfaces_layer_ptr, 
						in_adjacency_info_ptr->line_ptr);
					}
				}
			}
		
		if (src_in_adjacency_lptr)
			prg_list_destroy (src_in_adjacency_lptr, OPC_FALSE);
		}
	

	/* Take care of src's out adjacency. */
	/* Mark all current adjacencies in src's out adjacency table so that they */
	/* can be removed if not reset by this procedure. */
	src_out_adjacency_lptr = 
		prg_bin_hash_table_item_list_get (src_intf_info_ptr->out_adjacency_htptr);
	for (cell_ptr = prg_list_head_cell_get (src_out_adjacency_lptr);
		 cell_ptr;
		 cell_ptr = prg_list_cell_next_get (cell_ptr))
		{
		out_adjacency_info_ptr = (AnimT_Ospfv3_Manet_Adjacency_Info *)
			prg_list_cell_data_get (cell_ptr);
		out_adjacency_info_ptr->remove = OPC_TRUE;
		}
	

	for (cell_ptr = prg_list_head_cell_get (adjacency_list_ptr);
		 cell_ptr;
		 cell_ptr = prg_list_cell_next_get (cell_ptr))
		{
		dst_id = (Objid) prg_list_cell_data_get (cell_ptr);		
		dst_entity_ptr = Ovis_Entity_From_Objid_Get (dst_id, 
			OVISC_ENTITY_FROM_SITE_ONLY);		
	
		if (!dst_entity_ptr)
			{
			/* If destination is not associated with an ovis entity, 	*/
			/* skip to the next destination.*/
			continue;
			}
		
		dst_intf_key = tmp = 0;
		dst_intf_key = (OpT_uInt64) src_intf_info_ptr->area_id;
		dst_intf_key <<= 32;
		tmp = (OpT_uInt64) dst_id;
		dst_intf_key |= tmp;
		
		dst_intf_info_ptr = (AnimT_Ospfv3_Manet_Interface_Info *) 
			prg_bin_hash_table_item_get (AnimI_Ospfv3_Manet_Interface_Info_Htable_Ptr, 
				&dst_intf_key);
	
		if (!dst_intf_info_ptr)		
			{
			OvisT_3D_Position		entity_sphere_pos;
		
			dst_intf_info_ptr = anim_ospfv3_manet_interface_info_create ();

			prg_bin_hash_table_item_insert (AnimI_Ospfv3_Manet_Interface_Info_Htable_Ptr,
				&dst_intf_key, (void *) dst_intf_info_ptr, &dont_care);

			dst_intf_info_ptr->area_id = src_intf_info_ptr->area_id;
			dst_intf_info_ptr->node_id = dst_id;
			dst_intf_info_ptr->status = AnimC_Ospfv3_Manet_Interface_MDR_other ;

			Ovis_3D_Position_Entity_Set (&entity_sphere_pos, dst_entity_ptr);	
			dst_intf_info_ptr->sphere_ptr = 
				Ovis_Decoration_3D_Sphere_Create (entity_sphere_pos, 
					AnimI_Ospfv3_Manet_Interface_Diameter, 
					AnimI_Ospfv3_Manet_Interface_Diameter, 
					AnimI_Ospfv3_Manet_Interface_Diameter, 
					AnimI_Ospfv3_Manet_Interface_Color [dst_intf_info_ptr->status],
					OvisC_True, area_info_ptr->all_interfaces_layer_ptr, OPC_NIL, OPC_NIL);
			Ovis_Decoration_Transparency_Set (dst_intf_info_ptr->sphere_ptr, 
					AnimI_Ospfv3_Manet_Interface_Transparency [dst_intf_info_ptr->status]);
			
			/* dst interface is a new interface. So adjacency does not actually exist.	*/
			/* Create link for adjacency and add it to src's out and dst's in adjacency	*/
			/* tables. adjacency attached to a MDR_other node is of type other.*/		
			Ovis_3D_Position_Entity_Set (&from_pos, src_entity_ptr);
			Ovis_3D_Position_Entity_Set (&to_pos, dst_entity_ptr);
			line_ptr = Ovis_Decoration_3D_Line_Create (from_pos, to_pos, 
				AnimI_Ospfv3_Manet_Adjacency_Color[AnimC_Ospfv3_Manet_Adjacency_Type_Other], 
				AnimI_Ospfv3_Manet_Adjacency_Thickness[AnimC_Ospfv3_Manet_Adjacency_Type_Other], 
				area_info_ptr->all_interfaces_layer_ptr, OPC_NIL, OPC_NIL);
			Ovis_Line_Arrows_Set (line_ptr, OvisC_False, OvisC_True);
			Ovis_Decoration_Transparency_Set (line_ptr, 
				AnimI_Ospfv3_Manet_Adjacency_Transparency[AnimC_Ospfv3_Manet_Adjacency_Type_Other]);
			/* And make the line shown above terrain instead of through it */
			Ovis_3D_Line_Draw_Mode_Set (line_ptr,
				OvisC_3D_Line_Draw_Mode_Projected);
		
			out_adjacency_info_ptr = (AnimT_Ospfv3_Manet_Adjacency_Info *)
				prg_pmo_alloc (AnimI_Ospfv3_Manet_Adjacency_Info_Pmh);
			out_adjacency_info_ptr->node_id = dst_id;
			out_adjacency_info_ptr->line_ptr = line_ptr;
			out_adjacency_info_ptr->remove = OPC_FALSE;
			prg_bin_hash_table_item_insert (src_intf_info_ptr->out_adjacency_htptr, 
				&out_adjacency_info_ptr->node_id, (void *) out_adjacency_info_ptr, &dont_care);
			
			in_adjacency_info_ptr = (AnimT_Ospfv3_Manet_Adjacency_Info *) 
				prg_pmo_alloc (AnimI_Ospfv3_Manet_Adjacency_Info_Pmh);			
			in_adjacency_info_ptr->node_id = src_intf_info_ptr->node_id;
			in_adjacency_info_ptr->line_ptr = line_ptr;
			in_adjacency_info_ptr->remove = OPC_FALSE;
			prg_bin_hash_table_item_insert (dst_intf_info_ptr->in_adjacency_htptr, 
				&in_adjacency_info_ptr->node_id, (void *) in_adjacency_info_ptr, &dont_care);
			}
		else
			{
			/* src and dst interface already exists.*/
			
			/* 2 possible cases:
			adjacency between src and dst does not exist: create new adjacency (link)
			adjacency already exists: update type if needed
			*/
			
			/* Determine adjacency type based on src and dst interface status. */
			if (dst_intf_info_ptr->status == AnimC_Ospfv3_Manet_Interface_MDR_other || 
				src_intf_info_ptr->status == AnimC_Ospfv3_Manet_Interface_MDR_other)
				adjacency_type = AnimC_Ospfv3_Manet_Adjacency_Type_Other;
			else
				adjacency_type = AnimC_Ospfv3_Manet_Adjacency_Type_MDR;
			
			out_adjacency_info_ptr = (AnimT_Ospfv3_Manet_Adjacency_Info *)
				prg_bin_hash_table_item_get (src_intf_info_ptr->out_adjacency_htptr,
					&dst_id);
			
			if (!out_adjacency_info_ptr)
				{
				/* Adjacency does not exist. create new adjacency and Ovis link */
				Ovis_3D_Position_Entity_Set (&from_pos, src_entity_ptr);
				Ovis_3D_Position_Entity_Set (&to_pos, dst_entity_ptr);
				line_ptr = Ovis_Decoration_3D_Line_Create (from_pos, to_pos,
					AnimI_Ospfv3_Manet_Adjacency_Color[adjacency_type], 
					AnimI_Ospfv3_Manet_Adjacency_Thickness[adjacency_type], 
					area_info_ptr->all_interfaces_layer_ptr, OPC_NIL, OPC_NIL);
				Ovis_Line_Arrows_Set (line_ptr, OvisC_False, OvisC_True);
				Ovis_Decoration_Transparency_Set (line_ptr, 
					AnimI_Ospfv3_Manet_Adjacency_Transparency[adjacency_type]);
				/* And make the line shown above terrain instead of through it*/
				Ovis_3D_Line_Draw_Mode_Set (line_ptr,
					OvisC_3D_Line_Draw_Mode_Projected);

				/* If adjacency is of type MDR, add it to the MDR interfaces layer too. */
				if (adjacency_type == AnimC_Ospfv3_Manet_Adjacency_Type_MDR)
					Ovis_Layer_Decoration_Add (area_info_ptr->mdr_interfaces_layer_ptr, 
						line_ptr);
				
				out_adjacency_info_ptr = (AnimT_Ospfv3_Manet_Adjacency_Info *)
					prg_pmo_alloc (AnimI_Ospfv3_Manet_Adjacency_Info_Pmh);	
				out_adjacency_info_ptr->node_id = dst_id;
				out_adjacency_info_ptr->line_ptr = line_ptr;
				out_adjacency_info_ptr->remove = OPC_FALSE;
				prg_bin_hash_table_item_insert (src_intf_info_ptr->out_adjacency_htptr, 
					&out_adjacency_info_ptr->node_id, (void *) out_adjacency_info_ptr, &dont_care);
			
				in_adjacency_info_ptr = (AnimT_Ospfv3_Manet_Adjacency_Info *) 
					prg_pmo_alloc (AnimI_Ospfv3_Manet_Adjacency_Info_Pmh);			
				in_adjacency_info_ptr->node_id = src_intf_info_ptr->node_id;
				in_adjacency_info_ptr->line_ptr = line_ptr;
				in_adjacency_info_ptr->remove = OPC_FALSE;
				prg_bin_hash_table_item_insert (dst_intf_info_ptr->in_adjacency_htptr, 
					&in_adjacency_info_ptr->node_id, (void *) in_adjacency_info_ptr, &dont_care);
				}
			else
				{
				/* Adjacency exists. Mark it so that it is not removed. */
				out_adjacency_info_ptr->remove = OPC_FALSE;
				
				/* Determine if existing adjacency is of correct type. Update if needed. */
				Ovis_Decoration_Color_Get (out_adjacency_info_ptr->line_ptr, &adj_color);
				if (adj_color != AnimI_Ospfv3_Manet_Adjacency_Color[adjacency_type])
					{
					Ovis_Decoration_Color_Set (out_adjacency_info_ptr->line_ptr,
						AnimI_Ospfv3_Manet_Adjacency_Color[adjacency_type]);
					Ovis_Line_Thickness_Set (out_adjacency_info_ptr->line_ptr,
						AnimI_Ospfv3_Manet_Adjacency_Thickness[adjacency_type]);
		
					if (adjacency_type == AnimC_Ospfv3_Manet_Adjacency_Type_MDR)			
						{
						/* Adjacency became a MDR-adjacency. Add it to the MDR interfaces layer too. */
						Ovis_Layer_Decoration_Add (area_info_ptr->mdr_interfaces_layer_ptr, 
							out_adjacency_info_ptr->line_ptr);
						}
					else
						{
						/* Adjacency became an normal-adjacency. Remove it from the MDR interfaces layer. */
						Ovis_Layer_Decoration_Remove (area_info_ptr->mdr_interfaces_layer_ptr, 
							out_adjacency_info_ptr->line_ptr);
						}
					}
				else
					{
					/* Nothing to be done. Adjacency exists and is of correct type. */
					}
				}
			}
		}
	
	/* Remove old adjacencies from src's out and dst's in hash tables and destroy 3D lines if any */
	for (cell_ptr = prg_list_head_cell_get (src_out_adjacency_lptr);
		 cell_ptr;
		 cell_ptr = prg_list_cell_next_get (cell_ptr))
		{
		out_adjacency_info_ptr = (AnimT_Ospfv3_Manet_Adjacency_Info *)
			prg_list_cell_data_get (cell_ptr);
		
		if (out_adjacency_info_ptr->remove == OPC_TRUE)
			{
			/* Remove from src's out */
			prg_bin_hash_table_item_remove (src_intf_info_ptr->out_adjacency_htptr,
				&out_adjacency_info_ptr->node_id);

			dst_intf_key = tmp = 0;
			dst_intf_key = (OpT_uInt64) src_intf_info_ptr->area_id;
			dst_intf_key <<= 32;
			tmp = (OpT_uInt64) out_adjacency_info_ptr->node_id;
			dst_intf_key |= tmp;
		
			dst_intf_info_ptr = (AnimT_Ospfv3_Manet_Interface_Info *) 
				prg_bin_hash_table_item_get (AnimI_Ospfv3_Manet_Interface_Info_Htable_Ptr, 
					&dst_intf_key);
	
			/* Remove from dst's in */
			in_adjacency_info_ptr = 
				prg_bin_hash_table_item_remove (dst_intf_info_ptr->in_adjacency_htptr,
					&src_intf_info_ptr->node_id);
			
			/* Remove decoration from various layers. */
			Ovis_Decoration_Color_Get (out_adjacency_info_ptr->line_ptr, &adj_color);
			if (adj_color == 
				AnimI_Ospfv3_Manet_Adjacency_Color [AnimC_Ospfv3_Manet_Adjacency_Type_MDR])
				{
				Ovis_Layer_Decoration_Remove (area_info_ptr->mdr_interfaces_layer_ptr, 
					out_adjacency_info_ptr->line_ptr);
				}
			Ovis_Layer_Decoration_Remove (area_info_ptr->all_interfaces_layer_ptr, 
				out_adjacency_info_ptr->line_ptr);
				
			Ovis_Decoration_Destroy (out_adjacency_info_ptr->line_ptr);
			prg_mem_free (out_adjacency_info_ptr);
			prg_mem_free (in_adjacency_info_ptr);
			}
		}
	
	if (src_out_adjacency_lptr)
		prg_list_destroy (src_out_adjacency_lptr, OPC_FALSE);
	
	FOUT;
	}
	


static void 
anim_ospfv3_manet_interface_adjacency_setup (AnimT_Ospfv3_Manet_Area_Info *area_info_ptr, 
	OvisT_Entity *src_entity_ptr, 
	AnimT_Ospfv3_Manet_Interface_Info * src_intf_info_ptr, 
	PrgT_List * adjacency_list_ptr)
	{
	OvisT_Entity 							* dst_entity_ptr;
	AnimT_Ospfv3_Manet_Interface_Info		* dst_intf_info_ptr;
	AnimT_Ospfv3_Manet_Adjacency_Info		* in_adjacency_info_ptr;
	AnimT_Ospfv3_Manet_Adjacency_Info		* out_adjacency_info_ptr;
	OvisT_3D_Line 							* line_ptr;
	PrgT_List_Cell							* cell_ptr;
	void									* dont_care;
	AnimT_Ospfv3_Manet_Adjacency_Type		adjacency_type;
	Objid									dst_id;
	OpT_uInt64								dst_intf_key, tmp;
	OvisT_3D_Position 						from_pos, to_pos;
	
	FIN (anim_ospfv3_manet_interface_adjacency_setup ());
	
	/* src is new and has no in adjacency. */
	/* Take care of src's out adjacency. */
	for (cell_ptr = prg_list_head_cell_get (adjacency_list_ptr);
		 cell_ptr;
		 cell_ptr = prg_list_cell_next_get (cell_ptr))
		{
		dst_id = (Objid) prg_list_cell_data_get (cell_ptr);
	
		dst_entity_ptr = Ovis_Entity_From_Objid_Get (dst_id, 
			OVISC_ENTITY_FROM_SITE_ONLY);		
	
		if (!dst_entity_ptr)
			{
			/* If destination is not associated with an ovis entity, 	*/
			/* skip to the next destination.*/
			continue;
			}
		
		dst_intf_key = tmp = 0;
		dst_intf_key = (OpT_uInt64) src_intf_info_ptr->area_id;
		dst_intf_key <<= 32;
		tmp = (OpT_uInt64) dst_id;
		dst_intf_key |= tmp;
		
		dst_intf_info_ptr = (AnimT_Ospfv3_Manet_Interface_Info *) 
			prg_bin_hash_table_item_get (AnimI_Ospfv3_Manet_Interface_Info_Htable_Ptr, 
				&dst_intf_key);
	
		if (!dst_intf_info_ptr)		
			{
			OvisT_3D_Position		entity_sphere_pos;
		
			dst_intf_info_ptr = anim_ospfv3_manet_interface_info_create ();

			prg_bin_hash_table_item_insert (AnimI_Ospfv3_Manet_Interface_Info_Htable_Ptr,
				&dst_intf_key, (void *) dst_intf_info_ptr, &dont_care);

			dst_intf_info_ptr->area_id = src_intf_info_ptr->area_id;
			dst_intf_info_ptr->node_id = dst_id;
			dst_intf_info_ptr->status = AnimC_Ospfv3_Manet_Interface_MDR_other ;

			Ovis_3D_Position_Entity_Set (&entity_sphere_pos, dst_entity_ptr);	
			dst_intf_info_ptr->sphere_ptr = 
				Ovis_Decoration_3D_Sphere_Create (entity_sphere_pos, 
					AnimI_Ospfv3_Manet_Interface_Diameter, 
					AnimI_Ospfv3_Manet_Interface_Diameter, 
					AnimI_Ospfv3_Manet_Interface_Diameter, 
					AnimI_Ospfv3_Manet_Interface_Color [dst_intf_info_ptr->status],
					OvisC_True, area_info_ptr->all_interfaces_layer_ptr, OPC_NIL, OPC_NIL);			
			Ovis_Decoration_Transparency_Set (dst_intf_info_ptr->sphere_ptr, 
					AnimI_Ospfv3_Manet_Interface_Transparency [dst_intf_info_ptr->status]);
			
			/* adjacency attached to a MDR_other node is of type other. */
			adjacency_type = AnimC_Ospfv3_Manet_Adjacency_Type_Other;
			}
		else
			{
			/* Determine adjacency type based on interface status. */
			if (dst_intf_info_ptr->status == AnimC_Ospfv3_Manet_Interface_MDR_other || 
				src_intf_info_ptr->status == AnimC_Ospfv3_Manet_Interface_MDR_other)
				adjacency_type = AnimC_Ospfv3_Manet_Adjacency_Type_Other;
			else
				adjacency_type = AnimC_Ospfv3_Manet_Adjacency_Type_MDR;
			}
		
		/* src interface is a new interface. So none of the adjacencies actually exist.	*/
		/* Create links for adjacencies and add these adjacencies to src's out and dst's*/
		/* in adjacency hash tables. */
		Ovis_3D_Position_Entity_Set (&from_pos, src_entity_ptr);
		Ovis_3D_Position_Entity_Set (&to_pos, dst_entity_ptr);
		line_ptr = Ovis_Decoration_3D_Line_Create (from_pos, to_pos, 
			AnimI_Ospfv3_Manet_Adjacency_Color[adjacency_type], 
			AnimI_Ospfv3_Manet_Adjacency_Thickness[adjacency_type], 
			area_info_ptr->all_interfaces_layer_ptr, OPC_NIL, OPC_NIL);
		Ovis_Line_Arrows_Set (line_ptr, OvisC_False, OvisC_True);
		Ovis_Decoration_Transparency_Set (line_ptr, 
			AnimI_Ospfv3_Manet_Adjacency_Transparency[adjacency_type]);
		/* And make the line shown above terrain instead of through it*/
		Ovis_3D_Line_Draw_Mode_Set (line_ptr,
			OvisC_3D_Line_Draw_Mode_Projected);
		
		/* If adjacency is of type MDR, add it to the MDR interfaces layer too. */
		if (adjacency_type == AnimC_Ospfv3_Manet_Adjacency_Type_MDR)
			Ovis_Layer_Decoration_Add (area_info_ptr->mdr_interfaces_layer_ptr, 
					line_ptr);

		out_adjacency_info_ptr = (AnimT_Ospfv3_Manet_Adjacency_Info *)
			prg_pmo_alloc (AnimI_Ospfv3_Manet_Adjacency_Info_Pmh);
		out_adjacency_info_ptr->node_id = dst_id;
		out_adjacency_info_ptr->line_ptr = line_ptr;
		out_adjacency_info_ptr->remove = OPC_FALSE;
		prg_bin_hash_table_item_insert (src_intf_info_ptr->out_adjacency_htptr, 
			&out_adjacency_info_ptr->node_id, (void *) out_adjacency_info_ptr, &dont_care);
			
		in_adjacency_info_ptr = (AnimT_Ospfv3_Manet_Adjacency_Info *) 
			prg_pmo_alloc (AnimI_Ospfv3_Manet_Adjacency_Info_Pmh);			
		in_adjacency_info_ptr->node_id = src_intf_info_ptr->node_id;
		in_adjacency_info_ptr->line_ptr = line_ptr;
		in_adjacency_info_ptr->remove = OPC_FALSE;
		prg_bin_hash_table_item_insert (dst_intf_info_ptr->in_adjacency_htptr, 
			&in_adjacency_info_ptr->node_id, (void *) in_adjacency_info_ptr, &dont_care);
		}
	
	FOUT;
	}

static void
anim_ospfv3_manet_update (void)
	{
	AnimT_Ospfv3_Manet_Area_Info			* area_info_ptr;
	AnimT_Ospfv3_Manet_Interface_State		* interface_state_ptr;
	AnimT_Ospfv3_Manet_Interface_Info		* interface_info_ptr;
	void 									* dont_care;
	OvisT_Entity 							* entity_ptr;
	OpT_uInt64								interface_key = 0, tmp = 0;
	
	FIN (anim_ospfv3_manet_update ());

	/* Exit if global layer is not present. */
	if (AnimI_Ospfv3_Manet_Top_Layer == OPC_NIL)
		FOUT;
	
	interface_state_ptr = (AnimT_Ospfv3_Manet_Interface_State *)
		op_ev_state (op_ev_current ());
	
	if (!interface_state_ptr)
		{
		op_sim_error (OPC_SIM_ERROR_DIAGNOSTIC, "No associated event state.",
			OPC_NIL);
		FOUT;
		}
	
	/* Trace interface's status and list of adjacencies. */
	if (op_prg_odb_ltrace_active("3d_ospfv3_manet"))
		{
		PrgT_List			trace_out_list;
		PrgT_List_Cell		* cell_ptr;
		char 				ev_id_str [512], *trace_out_str;
	
		prg_list_init (&trace_out_list);
		anim_ospfv3_manet_interface_state_print_proc (interface_state_ptr, 
			&trace_out_list);
		
		op_ev_id_str_get (op_ev_current (), ev_id_str);	
		printf ("\nTime: %lf\t Event ID: %s\n", op_sim_time(), ev_id_str);
		
		for (cell_ptr = prg_list_head_cell_get (&trace_out_list); 
			 cell_ptr; 
			 cell_ptr = prg_list_cell_next_get (cell_ptr))
			{
			trace_out_str = (char *) prg_list_cell_data_get(cell_ptr);
			printf ("%s\n", trace_out_str);
			}
		
		prg_list_free (&trace_out_list);
		}
				
	entity_ptr = Ovis_Entity_From_Objid_Get (interface_state_ptr->node_id, 
		OVISC_ENTITY_FROM_SITE_ONLY);
	if (!entity_ptr)
		{
		char 	err_str [512];	
		sprintf (err_str, "Node %d has no associated entity.", 
			interface_state_ptr->node_id);
		op_sim_error (OPC_SIM_ERROR_DIAGNOSTIC, err_str, VOSC_NIL);

		/* Destroy the state */
		anim_ospfv3_manet_interface_state_destroy (interface_state_ptr);

		FOUT;
		}

	area_info_ptr = (AnimT_Ospfv3_Manet_Area_Info *) 
		prg_bin_hash_table_item_get (AnimI_Ospfv3_Manet_Area_Info_Htable_Ptr,
			&(interface_state_ptr->area_id));
	
	if (!area_info_ptr)
		{
		char					layer_name [512];
		
		area_info_ptr = (AnimT_Ospfv3_Manet_Area_Info *) 
			prg_pmo_alloc (AnimI_Ospfv3_Manet_Area_Info_Pmh);
		
		sprintf (layer_name, "Area %d", interface_state_ptr->area_id);
		area_info_ptr->area_layer_ptr = Ovis_Layer_Create (layer_name, OPC_NIL, 
			AnimI_Ospfv3_Manet_Top_Layer, OvisC_True, OPC_NIL, OPC_NIL);

		sprintf (layer_name, "All interfaces");
		area_info_ptr->all_interfaces_layer_ptr = Ovis_Layer_Create (layer_name, OPC_NIL, 
			area_info_ptr->area_layer_ptr, OvisC_True, OPC_NIL, OPC_NIL);

		sprintf (layer_name, "MDR interfaces");
		area_info_ptr->mdr_interfaces_layer_ptr = Ovis_Layer_Create (layer_name, OPC_NIL, 
			area_info_ptr->area_layer_ptr, OvisC_True, OPC_NIL, OPC_NIL);

		prg_bin_hash_table_item_insert (AnimI_Ospfv3_Manet_Area_Info_Htable_Ptr, 
			&(interface_state_ptr->area_id), (void *) area_info_ptr, &dont_care); 
		}
	
	interface_key = (OpT_uInt64) interface_state_ptr->area_id;
	interface_key <<= 32;
	tmp = (OpT_uInt64) interface_state_ptr->node_id;
	interface_key |= tmp;
	
	interface_info_ptr = (AnimT_Ospfv3_Manet_Interface_Info *) 
		prg_bin_hash_table_item_get (AnimI_Ospfv3_Manet_Interface_Info_Htable_Ptr,
			&interface_key);
	
	if (!interface_info_ptr)
		{
		OvisT_3D_Position		entity_sphere_pos;
		
		interface_info_ptr = anim_ospfv3_manet_interface_info_create ();
		
		prg_bin_hash_table_item_insert (AnimI_Ospfv3_Manet_Interface_Info_Htable_Ptr,
			&interface_key, (void *) interface_info_ptr, &dont_care);
				
		interface_info_ptr->area_id = interface_state_ptr->area_id;
		interface_info_ptr->node_id = interface_state_ptr->node_id;
		interface_info_ptr->status = interface_state_ptr->status;
		Ovis_3D_Position_Entity_Set (&entity_sphere_pos, entity_ptr);
		interface_info_ptr->sphere_ptr = 
			Ovis_Decoration_3D_Sphere_Create (entity_sphere_pos, 
			AnimI_Ospfv3_Manet_Interface_Diameter, 
			AnimI_Ospfv3_Manet_Interface_Diameter, 
			AnimI_Ospfv3_Manet_Interface_Diameter, 
			AnimI_Ospfv3_Manet_Interface_Color [interface_info_ptr->status], 
			OvisC_True, area_info_ptr->all_interfaces_layer_ptr, OPC_NIL, OPC_NIL);	
		Ovis_Decoration_Transparency_Set (interface_info_ptr->sphere_ptr, 
			AnimI_Ospfv3_Manet_Interface_Transparency [interface_info_ptr->status]);

		/* if interface status is not MDR-other, add it to the MDR interfaces layer too. */
		if (interface_info_ptr->status != AnimC_Ospfv3_Manet_Interface_MDR_other)
			{
			Ovis_Layer_Decoration_Add (area_info_ptr->mdr_interfaces_layer_ptr, 
				interface_info_ptr->sphere_ptr);
			}
				
		/* Setup Adjacencies */
		anim_ospfv3_manet_interface_adjacency_setup (area_info_ptr, 
			entity_ptr, 
			interface_info_ptr, 
			&interface_state_ptr->adjacency_objid_list);
		}
	else
		{
		AnimT_Ospfv3_Manet_Interface_Status		prev_intf_status = interface_info_ptr->status;

		if (prev_intf_status != interface_state_ptr->status)
			{
			interface_info_ptr->status = interface_state_ptr->status;
			Ovis_Decoration_Color_Set (interface_info_ptr->sphere_ptr, 
				AnimI_Ospfv3_Manet_Interface_Color [interface_info_ptr->status]);
			
			if (prev_intf_status == AnimC_Ospfv3_Manet_Interface_MDR_other)
				{
				/* If prev interface status is MDR-other and current status is not 		*/
				/* MDR-other, add it the MDR interfaces layer too. */
				Ovis_Layer_Decoration_Add (area_info_ptr->mdr_interfaces_layer_ptr, 
					interface_info_ptr->sphere_ptr);
				}
			else
				{
				/* If prev interface status is not MDR-other and current status is 		*/
				/* MDR-other, remove it from the MDR interfaces layer. */
				if (interface_info_ptr->status == AnimC_Ospfv3_Manet_Interface_MDR_other)
					Ovis_Layer_Decoration_Remove (area_info_ptr->mdr_interfaces_layer_ptr, 
						interface_info_ptr->sphere_ptr);
				
				}
			}
		
		/* Deal with changes in Adjacencies */
		anim_ospfv3_manet_interface_adjacency_update (area_info_ptr, 
			entity_ptr, 
			interface_info_ptr, 
			prev_intf_status, 
			&interface_state_ptr->adjacency_objid_list);
		}
	
	/* Destroy the state */
	anim_ospfv3_manet_interface_state_destroy (interface_state_ptr);
		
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
	void ovis_anim_ospfv3_manet (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ovis_anim_ospfv3_manet_init (int * init_block_ptr);
	void _op_ovis_anim_ospfv3_manet_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ovis_anim_ospfv3_manet_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ovis_anim_ospfv3_manet_alloc (VosT_Obtype, int);
	void _op_ovis_anim_ospfv3_manet_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ovis_anim_ospfv3_manet (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ovis_anim_ospfv3_manet ());

		{


		FSM_ENTER_NO_VARS ("ovis_anim_ospfv3_manet")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "ovis_anim_ospfv3_manet [init enter execs]")
				FSM_PROFILE_SECTION_IN ("ovis_anim_ospfv3_manet [init enter execs]", state0_enter_exec)
				{
				/* If 3D animations are enabled, perform appropriate initialization. */
				if (Ovis_Network_Visualization_Is_Enabled (OPC_NIL) == OvisC_True)
					{
					char 	layer_name [512];
					Objid 	self_id;
					int		i, trans;
				
					self_id = op_id_self ();
				
					op_ima_obj_attr_get_str (self_id, "Layer Name", 512, layer_name);
					
					op_ima_obj_attr_get_color (self_id, "MDR-Other Color", 
						&AnimI_Ospfv3_Manet_Interface_Color[AnimC_Ospfv3_Manet_Interface_MDR_other]);
					op_ima_obj_attr_get_int32 (self_id, "MDR-Other Transparency", &trans);
					AnimI_Ospfv3_Manet_Interface_Transparency[AnimC_Ospfv3_Manet_Interface_MDR_other] = trans;
					op_ima_obj_attr_get_color (self_id, "BMDR Color", 
						&AnimI_Ospfv3_Manet_Interface_Color[AnimC_Ospfv3_Manet_Interface_BMDR]);
					op_ima_obj_attr_get_int32 (self_id, "BMDR Transparency", &trans); 
					AnimI_Ospfv3_Manet_Interface_Transparency[AnimC_Ospfv3_Manet_Interface_BMDR] = trans;
					op_ima_obj_attr_get_color (self_id, "MDR Color", 
						&AnimI_Ospfv3_Manet_Interface_Color[AnimC_Ospfv3_Manet_Interface_MDR]);
					op_ima_obj_attr_get_int32 (self_id, "MDR Transparency", &trans);
					AnimI_Ospfv3_Manet_Interface_Transparency[AnimC_Ospfv3_Manet_Interface_MDR] = trans;
				
					op_ima_obj_attr_get_color (self_id, "Normal Adjacency Color", 
						&AnimI_Ospfv3_Manet_Adjacency_Color[AnimC_Ospfv3_Manet_Adjacency_Type_Other]);
					op_ima_obj_attr_get_int32 (self_id, "Normal Adjacency Transparency", &trans);
					AnimI_Ospfv3_Manet_Adjacency_Transparency[AnimC_Ospfv3_Manet_Adjacency_Type_Other] = trans;
					op_ima_obj_attr_get_color (self_id, "MDR Adjacency Color", 
						&AnimI_Ospfv3_Manet_Adjacency_Color[AnimC_Ospfv3_Manet_Adjacency_Type_MDR]);
					op_ima_obj_attr_get_int32 (self_id, "MDR Adjacency Transparency", &trans);
					AnimI_Ospfv3_Manet_Adjacency_Transparency[AnimC_Ospfv3_Manet_Adjacency_Type_MDR] = trans;
				
					op_ima_obj_attr_get_int32 (self_id, "Normal Adjacency Thickness", 	
						&i);
					AnimI_Ospfv3_Manet_Adjacency_Thickness[AnimC_Ospfv3_Manet_Adjacency_Type_Other] = i & 0xFF;
					op_ima_obj_attr_get_int32 (self_id, "MDR Adjacency Thickness", 	
						&i);
					AnimI_Ospfv3_Manet_Adjacency_Thickness[AnimC_Ospfv3_Manet_Adjacency_Type_MDR] = i & 0xFF;
					
					op_ima_obj_attr_get_dbl (self_id, "Interface Diameter", 
						&AnimI_Ospfv3_Manet_Interface_Diameter);
				
					/* Create Hash tables. */
					/* 32 areas */
					AnimI_Ospfv3_Manet_Area_Info_Htable_Ptr = 
						prg_bin_hash_table_create (5, sizeof (OspfT_Area_Id));
				
					/* 1024 interfaces */
					AnimI_Ospfv3_Manet_Interface_Info_Htable_Ptr = 
						prg_bin_hash_table_create (10, sizeof (OpT_uInt64));
				
					/* Initialize the memory handles */
					AnimI_Ospfv3_Manet_Area_Info_Pmh = 
						prg_pmo_define ("3D OSPFv3 MANET Area Info", 
							sizeof (AnimT_Ospfv3_Manet_Area_Info), 5);
				
					AnimI_Ospfv3_Manet_Interface_Info_Pmh = 	
						prg_pmo_define ("3D OSPFv3 MANET Interface Info", 
							sizeof (AnimT_Ospfv3_Manet_Interface_Info), 10);
				
					AnimI_Ospfv3_Manet_Adjacency_Info_Pmh = 	
						prg_pmo_define ("3D OSPFv3 MANET Adjacency Info", 
							sizeof (AnimT_Ospfv3_Manet_Adjacency_Info), 10);
				
					/* Initialize Globals */
					AnimE_Ospfv3_Manet_Interface_State_Pmh =
						prg_pmo_define ("3D OSPFv3 MANET Interface State",
							sizeof (AnimT_Ospfv3_Manet_Interface_State), 10);
				
					AnimE_Ospfv3_Manet_Mod_Objid = self_id;
				
					/* Create the top ovis layer. */
					AnimI_Ospfv3_Manet_Top_Layer = Ovis_Layer_Create (layer_name, OPC_NIL, 
						Ovis_Root_Layer_Get (), OvisC_True, OPC_NIL, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "ovis_anim_ospfv3_manet [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "update", "tr_1", "ovis_anim_ospfv3_manet [init -> update : default / ]")
				/*---------------------------------------------------------*/



			/** state (update) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "update", state1_enter_exec, "ovis_anim_ospfv3_manet [update enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ovis_anim_ospfv3_manet")


			/** state (update) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "update", "ovis_anim_ospfv3_manet [update exit execs]")


			/** state (update) transition processing **/
			FSM_TRANSIT_ONLY ((UPDATE), 1, state1_enter_exec, anim_ospfv3_manet_update();, update, "UPDATE", "anim_ospfv3_manet_update()", "update", "update", "tr_2", "ovis_anim_ospfv3_manet [update -> update : UPDATE / anim_ospfv3_manet_update()]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ovis_anim_ospfv3_manet")
		}
	}




void
_op_ovis_anim_ospfv3_manet_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_ovis_anim_ospfv3_manet_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ovis_anim_ospfv3_manet_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ovis_anim_ospfv3_manet_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ovis_anim_ospfv3_manet_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ovis_anim_ospfv3_manet)",
		sizeof (ovis_anim_ospfv3_manet_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ovis_anim_ospfv3_manet_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ovis_anim_ospfv3_manet_state * ptr;
	FIN_MT (_op_ovis_anim_ospfv3_manet_alloc (obtype))

	ptr = (ovis_anim_ospfv3_manet_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ovis_anim_ospfv3_manet [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ovis_anim_ospfv3_manet_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{

	FIN_MT (_op_ovis_anim_ospfv3_manet_svar (gen_ptr, var_name, var_p_ptr))

	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

